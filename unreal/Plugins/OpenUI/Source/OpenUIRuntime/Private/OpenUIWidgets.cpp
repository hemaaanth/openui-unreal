#include "OpenUIWidgets.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Rendering/DrawElementTypes.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableText.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Notifications/SProgressBar.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace OpenUIWidgets
{
static const FSlateBrush* Rounded()
{
    static const FSlateRoundedBoxBrush Brush(FLinearColor::White, 12.f);
    return &Brush;
}

static TSharedRef<STextBlock> Label(float Points, FLinearColor Tint, bool bBold = false)
{
    return SNew(STextBlock).Font(Font(Points, bBold)).ColorAndOpacity(Tint);
}

class SGroup final : public SOpenUIComponent
{
public:
    SLATE_BEGIN_ARGS(SGroup) {}
    SLATE_END_ARGS()

    void Construct(const FArguments&, const FString& Name)
    {
        SAssignNew(Box, SStackBox).Orientation(Orient_Vertical);
        if (Name == TEXT("Card"))
        {
            ChildSlot [ SNew(SBorder).BorderImage(Rounded()).BorderBackgroundColor(Panel).Padding(FMargin(32, 24))[Box.ToSharedRef()] ];
        }
        else if (Name == TEXT("FormControl"))
        {
            Heading = Label(17, Muted, true);
            ChildSlot
            [
                SNew(SVerticalBox)
                + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)[Heading.ToSharedRef()]
                + SVerticalBox::Slot().AutoHeight()[Box.ToSharedRef()]
            ];
        }
        else ChildSlot [Box.ToSharedRef()];
    }

    void Apply(const FItems& Items, const TOptional<FString>&) override
    {
        if (Heading) Heading->SetText(FText::FromString(String(Props, TEXT("label"))));
        const FString Direction = String(Props, TEXT("direction"));
        const bool bRow = ComponentType == TEXT("Table") || Direction == TEXT("row") ||
                          (ComponentType == TEXT("Buttons") && Direction != TEXT("column"));
        const FString Gap = String(Props, TEXT("gap"));
        const float Space = Gap == TEXT("none") ? 0.f : Gap == TEXT("s") ? 10.f : 16.f;
        int32 Prefix = 0;
        if (bRow == bHorizontal && Space == Spacing)
        {
            while (Prefix < Items.Num() && Prefix < Attached.Num() && Attached[Prefix] == Items[Prefix]) ++Prefix;
        }
        // Only edit slots from the first changed child. Keep earlier focus paths attached.
        while (Attached.Num() > Prefix) Box->RemoveSlot(Attached.Pop().ToSharedRef());
        bHorizontal = bRow;
        Spacing = Space;
        Box->SetOrientation(bRow ? Orient_Horizontal : Orient_Vertical);
        for (int32 I = Prefix; I < Items.Num(); ++I)
        {
            const float Pad = I ? Space : 0.f;
            if (bRow) Box->AddSlot().FillSize(1).Padding(Pad, 0, 0, 0)[Items[I].ToSharedRef()];
            else Box->AddSlot().AutoSize().Padding(0, Pad, 0, 0)[Items[I].ToSharedRef()];
            Attached.Add(Items[I]);
        }
    }
private:
    TSharedPtr<SStackBox> Box;
    TSharedPtr<STextBlock> Heading;
    FItems Attached;
    bool bHorizontal = false;
    float Spacing = 0;
};

class SContent final : public SOpenUIComponent
{
public:
    SLATE_BEGIN_ARGS(SContent) {}
    SLATE_END_ARGS()
    void Construct(const FArguments&, const FString& Name)
    {
        Main = Label(21, Ink);
        if (Name == TEXT("CardHeader"))
        {
            Main = Label(31, Ink, true);
            Detail = Label(18, Muted);
            ChildSlot
            [
                SNew(SVerticalBox)
                + SVerticalBox::Slot().AutoHeight()[Main.ToSharedRef()]
                + SVerticalBox::Slot().AutoHeight().Padding(0, 4, 0, 0)[Detail.ToSharedRef()]
            ];
        }
        else if (Name == TEXT("Tag"))
        {
            Main = Label(17, Mint, true);
            ChildSlot [ SNew(SBorder).BorderImage(Rounded()).BorderBackgroundColor(Night)
                .Padding(FMargin(16, 8)).HAlign(HAlign_Center)[Main.ToSharedRef()] ];
        }
        else if (Name == TEXT("Separator"))
        {
            ChildSlot [ SNew(SBox).HeightOverride(2)
                [ SNew(SBorder).BorderImage(WhiteBrush()).BorderBackgroundColor(FLinearColor(0.08f, 0.15f, 0.22f)) ] ];
        }
        else
        {
            Main->SetAutoWrapText(true);
            ChildSlot [Main.ToSharedRef()];
        }
    }
    void Apply(const FItems&, const TOptional<FString>&) override
    {
        FString Display = String(Props, TEXT("text"));
        if (Detail)
        {
            Display = String(Props, TEXT("title"));
            const FString Subtitle = String(Props, TEXT("subtitle"));
            Detail->SetText(FText::FromString(Subtitle));
            Detail->SetVisibility(Subtitle.IsEmpty() ? EVisibility::Collapsed : EVisibility::Visible);
        }
        else if (ComponentType == TEXT("Metric"))
        {
            Display = String(Props, TEXT("label")) + TEXT("     /     ") +
                String(Props, TEXT("value")) + TEXT(" ") + String(Props, TEXT("unit"));
            Main->SetFont(Font(25, true));
            Main->SetColorAndOpacity(FSlateColor(Mint));
        }
        else if (ComponentType == TEXT("Beacon"))
        {
            Display = String(Props, TEXT("label"));
            Main->SetFont(Font(17, true));
            Main->SetColorAndOpacity(FSlateColor(String(Props, TEXT("status")) == TEXT("watch") ? Gold : Mint));
        }
        else if (ComponentType == TEXT("Callout"))
        {
            Display = String(Props, TEXT("title")) + TEXT("\n") + String(Props, TEXT("body"));
            Main->SetFont(Font(18, true));
            Main->SetColorAndOpacity(FSlateColor(String(Props, TEXT("severity")) == TEXT("critical")
                ? FLinearColor(1.f, .22f, .11f) : Mint));
        }
        else if (ComponentType == TEXT("TextContent"))
        {
            const FString Variant = String(Props, TEXT("size"));
            const bool bSmall = Variant.StartsWith(TEXT("small"));
            Main->SetFont(Font(bSmall ? 17 : Variant.StartsWith(TEXT("large")) ? 26 : 21, Variant.EndsWith(TEXT("heavy"))));
            Main->SetColorAndOpacity(FSlateColor(bSmall ? Muted : Ink));
        }
        else if (ComponentType == TEXT("Tag"))
        {
            const FString Tone = String(Props, TEXT("variant"));
            Main->SetColorAndOpacity(FSlateColor(Tone == TEXT("warning") ? Gold : Tone == TEXT("success") ? Mint :
                Tone == TEXT("danger") ? FLinearColor(1.f, .25f, .15f) : Muted));
        }
        else if (ComponentType == TEXT("SelectItem")) Display = String(Props, TEXT("label"));
        else if (ComponentType == TEXT("Series")) Display = String(Props, TEXT("category"));
        else if (ComponentType != TEXT("Separator"))
        {
            Display = TEXT("Unsupported component   /   ") + ComponentType;
            Main->SetColorAndOpacity(FSlateColor(Gold));
        }
        Main->SetText(FText::FromString(Display));
    }
private:
    TSharedPtr<STextBlock> Main, Detail;
};

class SColumn final : public SOpenUIComponent
{
public:
    SLATE_BEGIN_ARGS(SColumn) {}
    SLATE_END_ARGS()
    void Construct(const FArguments&, const FString&)
    {
        ChildSlot [SAssignNew(Rows, SVerticalBox)];
    }
    void Apply(const FItems&, const TOptional<FString>&) override
    {
        const auto& Data = Array(Props, TEXT("data"));
        while (Cells.Num() > Data.Num() + 1) Rows->RemoveSlot(Cells.Pop());
        for (int32 I = 0; I <= Data.Num(); ++I)
        {
            if (I == Cells.Num())
            {
                const auto Cell = Label(I ? 20 : 17, I ? Ink : Mint, !I);
                Cells.Add(Cell);
                Rows->AddSlot().AutoHeight().Padding(0, 7)[Cell];
            }
            FString Display = String(Props, TEXT("label"));
            if (I && !Data[I-1]->TryGetString(Display)) Display = TEXT("–");
            Cells[I]->SetText(FText::FromString(Display));
        }
    }
private:
    TSharedPtr<SVerticalBox> Rows;
    TArray<TSharedRef<STextBlock>> Cells;
};

class SControl final : public SOpenUIComponent
{
public:
    SLATE_BEGIN_ARGS(SControl) {}
    SLATE_END_ARGS()
    void Construct(const FArguments&, const FString& Name)
    {
        if (Name == TEXT("Input"))
        {
            Editor = SNew(SEditableText).Font(Font(22)).ColorAndOpacity(Ink)
                .SelectAllTextWhenFocused(true).OnTextChanged(this, &SControl::Changed);
            FocusTarget = Editor;
        }
        else
        {
            Caption = Label(21, Ink, true);
            ButtonStyle.SetNormal(FSlateRoundedBoxBrush(FLinearColor::White, 8.f))
                .SetHovered(FSlateRoundedBoxBrush(FLinearColor(.88f, .93f, 1.f), 8.f))
                .SetPressed(FSlateRoundedBoxBrush(FLinearColor(.6f, .72f, .78f), 8.f));
            FocusTarget = SNew(SButton).ButtonStyle(&ButtonStyle).ButtonColorAndOpacity_Lambda([this]()
                { return FSlateColor(Fill); }).ContentPadding(FMargin(20, 13)).HAlign(HAlign_Center)
                .OnClicked(this, &SControl::Pressed)[Caption.ToSharedRef()];
        }
        ChildSlot
        [
            SNew(SBorder).BorderImage(Rounded()).Padding(5)
            .BorderBackgroundColor_Lambda([this]() { return FSlateColor(FocusTarget->HasKeyboardFocus() ? Gold : Panel); })
            [
                SNew(SBorder).BorderImage(Rounded()).BorderBackgroundColor(Night)
                .Padding(Editor ? FMargin(20, 13) : FMargin(0))[FocusTarget.ToSharedRef()]
            ]
        ];
    }
    void Apply(const FItems& Items, const TOptional<FString>& Value) override
    {
        if (Editor)
        {
            if (LastProps.Pin() != Props)
            {
                LastProps = Props;
                Editor->SetHintText(FText::FromString(String(Props, TEXT("placeholder"))));
                Editor->SetIsPassword(String(Props, TEXT("type")) == TEXT("password"));
            }
            // Never echo an edit into Slate. SetText can move the caret and selection.
            if (Value.IsSet() && !Editor->GetText().ToString().Equals(Value.GetValue(), ESearchCase::CaseSensitive))
            {
                TGuardValue<bool> Guard(bApplying, true);
                Editor->SetText(FText::FromString(Value.GetValue()));
            }
        }
        else if (ComponentType == TEXT("Switch"))
        {
            if (Value.IsSet()) bOn = Value.GetValue().ToBool();
            ShowSwitch();
        }
        else if (ComponentType == TEXT("Select"))
        {
            Choices = Items;
            if (Value.IsSet()) Selected = Value.GetValue();
            ShowChoice();
        }
        else
        {
            const bool bPrimary = String(Props, TEXT("variant")) != TEXT("secondary");
            Fill = bPrimary ? Mint : FLinearColor(.085f, .16f, .25f);
            Caption->SetColorAndOpacity(FSlateColor(bPrimary ? Night : Ink));
            Caption->SetText(FText::FromString(String(Props, TEXT("label"))));
        }
    }

    bool SetControlValue(const FString& Value) override
    {
        if (ComponentType != TEXT("Switch") || !Edit) return false;
        if (Value != TEXT("true") && Value != TEXT("false")) return false;
        bOn = Value.ToBool();
        ShowSwitch();
        Edit(bOn ? TEXT("true") : TEXT("false"));
        return true;
    }
private:
    void ShowSwitch()
    {
        Fill = bOn ? Mint : FLinearColor(.085f, .16f, .25f);
        Caption->SetColorAndOpacity(FSlateColor(bOn ? Night : Ink));
        FString Display = String(Props, TEXT("label"));
        if (Display.IsEmpty()) Display = String(Props, TEXT("name"));
        Caption->SetText(FText::FromString(Display + (bOn ? TEXT("    On") : TEXT("    Off"))));
    }
    void Changed(const FText& Text)
    {
        if (!bApplying && Edit) Edit(Text.ToString());
    }
    void ShowChoice()
    {
        FString Display = String(Props, TEXT("placeholder"));
        Current = INDEX_NONE;
        for (int32 I = 0; I < Choices.Num(); ++I)
        {
            if (String(Choices[I]->Props, TEXT("value")) == Selected)
            {
                Current = I;
                Display = String(Choices[I]->Props, TEXT("label"));
            }
        }
        Caption->SetText(FText::FromString(Display + TEXT("    ›")));
    }
    FReply Pressed()
    {
        if (ComponentType == TEXT("Button")) Click();
        else if (ComponentType == TEXT("Switch")) SetControlValue(bOn ? TEXT("false") : TEXT("true"));
        else if (Choices.Num())
        {
            Selected = String(Choices[(Current + 1) % Choices.Num()]->Props, TEXT("value"));
            ShowChoice();
            Edit(Selected);
        }
        return FReply::Handled();
    }
    FLinearColor Fill = Night;
    FButtonStyle ButtonStyle;
    TWeakPtr<FJsonObject> LastProps;
    TSharedPtr<SEditableText> Editor;
    TSharedPtr<STextBlock> Caption;
    FItems Choices;
    FString Selected;
    int32 Current = INDEX_NONE;
    bool bApplying = false;
    bool bOn = false;
};

class SRangeControl final : public SOpenUIComponent
{
public:
    SLATE_BEGIN_ARGS(SRangeControl) {}
    SLATE_END_ARGS()

    void Construct(const FArguments&, const FString& Name)
    {
        Caption = Label(17, Ink, true);
        TSharedPtr<SWidget> Bar;
        if (Name == TEXT("Slider"))
        {
            FocusTarget = SNew(SSlider)
                .SliderBarColor(Muted).SliderHandleColor(Mint)
                .Value_Lambda([this]() { return Fraction(); })
                .StepSize_Lambda([this]() { return Step > 0 && High > Low ? Step / (High - Low) : .01f; })
                .OnValueChanged(this, &SRangeControl::Dragged);
            Bar = FocusTarget;
        }
        else
        {
            Bar = SNew(SProgressBar).FillColorAndOpacity(Mint)
                .Percent_Lambda([this]() { return TOptional<float>(Fraction()); });
        }

        ChildSlot
        [
            SNew(SBorder).BorderImage(Rounded()).Padding(5)
            .BorderBackgroundColor_Lambda([this]()
                { return FSlateColor(FocusTarget && FocusTarget->HasKeyboardFocus() ? Gold : Panel); })
            [
                SNew(SBorder).BorderImage(Rounded()).BorderBackgroundColor(Night).Padding(FMargin(16, 10))
                [
                    SNew(SVerticalBox)
                    + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)[Caption.ToSharedRef()]
                    + SVerticalBox::Slot().AutoHeight()[SNew(SBox).HeightOverride(FocusTarget ? 24.f : 12.f)[Bar.ToSharedRef()]]
                ]
            ]
        ];
    }

    void Apply(const FItems&, const TOptional<FString>& Value) override
    {
        Low = Step = 0;
        High = 1;
        Props->TryGetNumberField(TEXT("min"), Low);
        Props->TryGetNumberField(TEXT("max"), High);
        Props->TryGetNumberField(TEXT("step"), Step);
        High = FMath::Max(Low, High);
        if (Value.IsSet()) Amount = FCString::Atof(*Value.GetValue());
        Amount = FMath::Clamp(Amount, Low, High);
        RefreshCaption();
    }

    bool SetControlValue(const FString& Value) override
    {
        if (!FocusTarget || !Value.IsNumeric()) return false;
        return Commit(FCString::Atof(*Value));
    }

private:
    float Fraction() const { return High > Low ? (Amount - Low) / (High - Low) : 0.f; }

    void RefreshCaption()
    {
        FString Display = String(Props, TEXT("label"));
        if (Display.IsEmpty()) Display = String(Props, TEXT("name"));
        if (!Display.IsEmpty()) Display += TEXT("    ");
        Display += FString::SanitizeFloat(Amount, 0);
        if (!FocusTarget) Display += TEXT(" / ") + FString::SanitizeFloat(High, 0);
        Caption->SetText(FText::FromString(Display));
    }

    void Dragged(float Position)
    {
        Commit(Low + Position * (High - Low));
    }

    bool Commit(float Requested)
    {
        if (!Edit || !FMath::IsFinite(Requested) || High <= Low) return false;
        Amount = FMath::Clamp(Requested, Low, High);
        if (Step > 0)
        {
            Amount = FMath::Clamp(Low + FMath::RoundToFloat((Amount - Low) / Step) * Step, Low, High);
        }
        RefreshCaption();
        Edit(FString::SanitizeFloat(Amount, 0));
        return true;
    }

    TSharedPtr<STextBlock> Caption;
    float Low = 0, High = 1, Step = 0, Amount = 0;
};

class SPlot final : public SOpenUIComponent
{
public:
    SLATE_BEGIN_ARGS(SPlot) {}
    SLATE_END_ARGS()
    void Construct(const FArguments&, const FString&)
    {
        ChildSlot [ SAssignNew(Frame, SBox).HeightOverride(290) ];
    }
    void Apply(const FItems& Items, const TOptional<FString>&) override
    {
        Series = Items;
        float Height = 290;
        Props->TryGetNumberField(TEXT("height"), Height);
        Frame->SetHeightOverride(FMath::Clamp(Height, 180.f, 640.f));
        Invalidate(EInvalidateWidgetReason::Paint);
    }
    int32 OnPaint(const FPaintArgs&, const FGeometry& Geo, const FSlateRect&, FSlateWindowElementList& Out,
                  int32 Layer, const FWidgetStyle&, bool) const override
    {
        const FValues& Labels = Array(Props, TEXT("labels"));
        const FVector2f Extent(Geo.GetLocalSize());
        if (Labels.IsEmpty() || Series.IsEmpty() || Extent.X < 120) return Layer;
        const bool bBars = ComponentType == TEXT("BarChart");
        const float Step = (Extent.X - 32) / Labels.Num();
        const float Bottom = Extent.Y - 40;
        float High = 1, Low = 0;
        for (const auto& Row : Series)
        {
            for (const auto& Value : Array(Row->Props, TEXT("values")))
            {
                float Y;
                if (!Value->TryGetNumber(Y)) continue;
                High = FMath::Max(High, Y);
                Low = FMath::Min(Low, Y);
            }
        }
        const auto ScreenY = [&](float V) { return Bottom - (Bottom - 74) * (V - Low) / (High - Low); };
        const auto TextAt = [&](float X, float Y, const FString& Text, FLinearColor Tint)
        {
            FSlateDrawElement::MakeText(Out, Layer + 3, Geo.ToPaintGeometry(FSlateLayoutTransform(FVector2f(X,Y))),
                Text, Font(16, true), ESlateDrawEffect::None, Tint);
        };
        const auto Rect = [&](float X, float Y, float W, float H, FLinearColor Tint)
        {
            FSlateDrawElement::MakeBox(Out, Layer + 1, Geo.ToPaintGeometry(FVector2f(W,H), FSlateLayoutTransform(FVector2f(X,Y))),
                WhiteBrush(), ESlateDrawEffect::None, Tint);
        };
        for (int32 I = 0; I <= 3; ++I)
        {
            Rect(0, ScreenY(Low + (High - Low) * I / 3), Extent.X, 1, FLinearColor(.09f, .16f, .22f));
        }
        for (int32 I = 0; I < Labels.Num(); ++I)
        {
            FString Tick;
            if (Labels[I]->TryGetString(Tick)) TextAt(2 + Step * (I + .5f), Bottom + 7, Tick, Muted);
        }
        const FLinearColor Palette[] = { Mint, Gold, FLinearColor(.18f, .53f, 1.f) };
        for (int32 J = 0; J < Series.Num(); ++J)
        {
            const auto& Row = Series[J]->Props;
            const auto& Values = Array(Row, TEXT("values"));
            const FLinearColor Tint = Palette[(J + (bBars ? 0 : 1)) % 3];
            TextAt(J * Extent.X / Series.Num(), 0, String(Row, TEXT("category")), Tint);
            TArray<FVector2f> Points;
            auto Flush = [&]()
            {
                if (Points.Num() > 1) FSlateDrawElement::MakeLines(Out, Layer + 2, Geo.ToPaintGeometry(),
                    Points, ESlateDrawEffect::None, Tint, true, 5.f);
                Points.Reset();
            };
            for (int32 I = 0; I < FMath::Min(Labels.Num(), Values.Num()); ++I)
            {
                float V;
                if (!Values[I]->TryGetNumber(V)) { Flush(); continue; }
                const float Width = Step * .55f / Series.Num();
                const float X = 16 + Step * (I + .5f) + (bBars ? Width * (J - (Series.Num()-1) * .5f) : 0);
                const float Y = ScreenY(V);
                if (bBars) Rect(X - Width/2, FMath::Min(Y, ScreenY(0)), Width, FMath::Abs(ScreenY(0) - Y), Tint);
                else
                {
                    Points.Emplace(X,Y);
                    Rect(X - 6, Y - 6, 12, 12, Tint);
                }
                TextAt(X - 12, Y - 34, FString::SanitizeFloat(V, 0), Ink);
            }
            Flush();
        }
        return Layer + 3;
    }
private:
    TSharedPtr<SBox> Frame;
    FItems Series;
};

TSharedRef<SOpenUIComponent> Placeholder(const FString& Name)
{
    return SNew(SContent, Name);
}

FOpenUIRegistry Builtins()
{
    FOpenUIRegistry Result;
    for (const auto* Name : {TEXT("Stack"), TEXT("Card"), TEXT("Table"), TEXT("Form"), TEXT("FormControl"), TEXT("Buttons")})
        Result.Add(Name, [](const FString& Kind) { return SNew(SGroup, Kind); });
    for (const auto* Name : {TEXT("Metric"), TEXT("Beacon"), TEXT("Callout"), TEXT("TextContent"), TEXT("CardHeader"), TEXT("Tag"), TEXT("Separator"), TEXT("SelectItem"), TEXT("Series")})
        Result.Add(Name, &Placeholder);
    for (const auto* Name : {TEXT("Button"), TEXT("Input"), TEXT("Select"), TEXT("Switch")})
        Result.Add(Name, [](const FString& Kind) { return SNew(SControl, Kind); });
    for (const auto* Name : {TEXT("Slider"), TEXT("Progress")})
        Result.Add(Name, [](const FString& Kind) { return SNew(SRangeControl, Kind); });
    Result.Add(TEXT("Col"), [](const FString& Kind) { return SNew(SColumn, Kind); });
    for (const auto* Name : {TEXT("BarChart"), TEXT("LineChart")})
        Result.Add(Name, [](const FString& Kind) { return SNew(SPlot, Kind); });
    return Result;
}
}
