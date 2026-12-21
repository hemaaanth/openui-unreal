#include "SOpenUIView.h"
#include "OpenUISession.h"
#include "OpenUIWidgets.h"
#include "Framework/Application/SlateApplication.h"
#include "Input/Events.h"
#include "InputCoreTypes.h"
#include "Serialization/JsonSerializer.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SNullWidget.h"
#include "Widgets/Text/STextBlock.h"

using namespace OpenUIWidgets;

void SOpenUIView::Construct(const FArguments& Args)
{
    Registry = Builtins();
    Registry.Append(Args._Components);
    HostEvent = Args._OnHostEvent;
    ChildSlot
    [
        SNew(SBorder).BorderImage(WhiteBrush()).BorderBackgroundColor(Night).Padding(FMargin(32, 18))
        [
            SNew(SVerticalBox)
            + SVerticalBox::Slot().AutoHeight()
            [ SAssignNew(WarningText, STextBlock).Font(Font(18)).ColorAndOpacity(Gold).Visibility(EVisibility::Collapsed) ]
            + SVerticalBox::Slot().FillHeight(1)
            [
                SAssignNew(Scroller, SScrollBox).AllowOverscroll(EAllowOverscroll::No)
                + SScrollBox::Slot().Padding(0, 0, 16, 0)
                [ SAssignNew(Mount, SBox) ]
            ]
        ]
    ];
    SetLibraryJson(Args._LibraryJson);
}

void SOpenUIView::SetLibraryJson(const FString& LibraryJson)
{
    Session = MakeShared<FOpenUISession>(LibraryJson);
    ClearTree();
}

void SOpenUIView::ClearTree()
{
    Mount->SetContent(SNullWidget::NullWidget);
    Mounted.Reset();
    RootKey.Reset();
    Nodes.Reset();
    FocusOrder.Reset();
    WarningText->SetVisibility(EVisibility::Collapsed);
    ScrollTo(0);
    Revision = Session->Revision();
    SnapshotRoot.Reset();
    OnSnapshot.Broadcast(SnapshotRoot);
}

void SOpenUIView::Reset()
{
    Session->Reset();
    // Reset preserves the previous diff base. Consume the removals before discarding our nodes.
    Session->Patches();
    ClearTree();
}

void SOpenUIView::PushChunk(TConstArrayView<uint8> Bytes)
{
    Session->Push(Bytes);
    UpdateTree();
}

void SOpenUIView::SetToolResult(const FString& Tool, const FString& Json)
{
    Session->SetToolResult(Tool, Json);
    UpdateTree();
}

void SOpenUIView::EndStream()
{
    Session->End();
    UpdateTree();
}

void SOpenUIView::DeliverEvents()
{
    FValues Events;
    if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Session->Events()), Events)) return;
    for (const FValue& Event : Events)
    {
        const FObject Data = Object(Event);
        if (Data) HostEvent.ExecuteIfBound(String(Data, TEXT("type")), Data);
    }
}

void SOpenUIView::UpdateTree()
{
    if (Revision != Session->Revision())
    {
        FValues Ops;
        FObject Snapshot;
        if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Session->Snapshot()), Snapshot) || !Snapshot ||
            !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Session->Patches()), Ops)) return;
        Revision = Session->Revision();
        Dirty.Reset();
        for (const FValue& Op : Ops)
        {
            const FObject Data = Object(Op);
            const FString Kind = String(Data, TEXT("op"));
            const FString Id = String(Data, TEXT("key"));
            if (Kind == TEXT("root")) RootKey = Id;
            if (Kind == TEXT("remove")) Nodes.Remove(Id);
            if (Kind != TEXT("upsert")) continue;
            const FString Name = String(Data, TEXT("type"));
            auto& Node = Nodes.FindOrAdd(Id);
            if (!Node || Node->ComponentType != Name)
            {
                const FOpenUIFactory* Factory = Registry.Find(Name);
                Node = Factory && *Factory ? (*Factory)(Name) : Placeholder(Name);
                Node->NodeKey = Id;
                Node->ComponentType = Name;
                const TWeakPtr<SOpenUIView> Weak = SharedThis(this);
                Node->Click = [Weak, Id]()
                {
                    if (auto View = Weak.Pin())
                    {
                        View->Session->Click(Id);
                        View->UpdateTree();
                    }
                };
                Node->Edit = [Weak, Id](const FString& Value)
                {
                    if (auto View = Weak.Pin())
                    {
                        View->Session->Type(Id, Value);
                        View->UpdateTree();
                    }
                };
            }
            Node->Props = Object(Data->TryGetField(TEXT("props")));
            if (!Node->Props) Node->Props = MakeShared<FJsonObject>();
            Dirty.Add(Id);
        }

        FocusOrder.Reset();
        TSet<FString> Seen;
        ApplyBranch(RootKey, Seen, Object(Snapshot->TryGetField(TEXT("state"))));
        const auto Root = FindNode(RootKey);
        if (Root != Mounted.Pin() || (!Root && !Seen.Num()))
        {
            Mount->SetContent(Root ? StaticCastSharedRef<SWidget>(Root.ToSharedRef()) : SNullWidget::NullWidget);
            Mounted = Root;
        }
        FString Unknown;
        for (const auto& Problem : Array(Snapshot, TEXT("errors")))
        {
            const auto Error = Object(Problem);
            if (String(Error, TEXT("code")) == TEXT("unknown-component"))
            {
                Unknown = TEXT("Unknown component in ") + String(Error, TEXT("statementId"));
                break;
            }
        }
        WarningText->SetText(FText::FromString(Unknown));
        WarningText->SetVisibility(Unknown.IsEmpty() ? EVisibility::Collapsed : EVisibility::Visible);
        SnapshotRoot = Snapshot->TryGetField(TEXT("root"));
        OnSnapshot.Broadcast(SnapshotRoot);
    }
    DeliverEvents();
}

void SOpenUIView::ApplyBranch(const FString& NodeKey, TSet<FString>& Seen, const FObject& State)
{
    auto Node = FindNode(NodeKey);
    if (!Node || Seen.Contains(NodeKey)) return;
    Seen.Add(NodeKey);
    const int32 FocusIndex = FocusOrder.Num();
    FItems Items;
    bool bChanged = Dirty.Contains(NodeKey);
    auto AddItem = [&](const FValue& Ref)
    {
        const FString Id = String(Object(Ref), TEXT("$node"));
        if (Id.IsEmpty() || Seen.Contains(Id) || !Nodes.Contains(Id)) return;
        ApplyBranch(Id, Seen, State);
        Items.Add(FindNode(Id));
        bChanged |= Dirty.Contains(Id);
    };
    auto Collect = [&](const FValue& Value)
    {
        const FValues* List = nullptr;
        if (Value && Value->TryGetArray(List))
        {
            for (const auto& Item : *List) AddItem(Item);
        }
        else AddItem(Value);
    };
    if (Node->ComponentType == TEXT("Form"))
    {
        Collect(Node->Props->TryGetField(TEXT("fields")));
        Collect(Node->Props->TryGetField(TEXT("buttons")));
    }
    else
    {
        for (const auto& Pair : Node->Props->Values) Collect(Pair.Value);
    }

    // Stream and @Set values may be JSON numbers or booleans, even though
    // the session's text-edit path and component Apply interface use strings.
    auto Scalar = [](const FObject& Source, const TCHAR* Field) -> FString
    {
        const auto Data = Source ? Source->TryGetField(Field) : nullptr;
        if (Data && Data->Type == EJson::Boolean) return Data->AsBool() ? TEXT("true") : TEXT("false");
        if (Data && Data->Type == EJson::Number) return FString::SanitizeFloat(Data->AsNumber(), 0);
        return String(Source, Field);
    };
    TOptional<FString> Value;
    const auto Prop = Node->Props->TryGetField(TEXT("value"));
    const FString Binding = String(Object(Prop), TEXT("$binding"));
    if (!Binding.IsEmpty())
    {
        Value = Scalar(State, *Binding);
        bChanged = true;
    }
    else if (Prop) Value = Scalar(Node->Props, TEXT("value"));
    if (bChanged) Node->Apply(Items, Value);
    // Tabs only have a focus target once their first header is available.
    if (Node->FocusTarget) FocusOrder.Insert(NodeKey, FocusIndex);
}

TSharedPtr<SOpenUIComponent> SOpenUIView::FindNode(const FString& NodeKey) const
{
    return Nodes.FindRef(NodeKey);
}

float SOpenUIView::ScrollOffset() const { return Scroller->GetScrollOffset(); }
float SOpenUIView::ScrollLimit() const { return Scroller->GetScrollOffsetOfEnd(); }
void SOpenUIView::ScrollTo(float Offset) { Scroller->SetScrollOffset(FMath::Max(0.f, Offset)); }

bool SOpenUIView::SetControlValue(const FString& NodeKey, const FString& Value)
{
    const auto Node = FindNode(NodeKey);
    return Node && Node->SetControlValue(Value);
}

bool SOpenUIView::FocusNode(const FString& NodeKey, bool bReveal)
{
    auto Node = FindNode(NodeKey);
    if (!Node || !Node->FocusTarget) return false;
    // Inactive tab pages stay mounted, but must not receive gamepad focus.
    for (TSharedPtr<SWidget> Parent = Node; Parent; Parent = Parent->GetParentWidget())
        if (!Parent->GetVisibility().IsVisible()) return false;
    if (!FSlateApplication::Get().SetKeyboardFocus(Node->FocusTarget, EFocusCause::Navigation)) return false;
    if (bReveal) Scroller->ScrollDescendantIntoView(Node, false, EDescendantScrollDestination::IntoView, 24);
    return true;
}

FString SOpenUIView::FocusedKey() const
{
    for (const auto& Id : FocusOrder)
    {
        if (Nodes[Id]->HasControlFocus()) return Id;
    }
    return {};
}

FReply SOpenUIView::OnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
    const FKey Button = Event.GetKey();
    const bool bNext = Button == EKeys::Gamepad_DPad_Down || Button == EKeys::Gamepad_DPad_Right;
    const bool bBack = Button == EKeys::Gamepad_DPad_Up || Button == EKeys::Gamepad_DPad_Left;
    if ((bNext || bBack) && !FocusOrder.IsEmpty())
    {
        const FString Key = FocusedKey();
        if (Button == EKeys::Gamepad_DPad_Left || Button == EKeys::Gamepad_DPad_Right)
        {
            const auto Control = FindNode(Key);
            if (Control && Control->StepControl(bNext ? 1 : -1)) return FReply::Handled();
        }
        const int32 Count = FocusOrder.Num();
        const int32 Index = FocusOrder.IndexOfByKey(Key);
        const int32 Start = Index == INDEX_NONE && bBack ? 0 : Index;
        for (int32 Offset = 1; Offset <= Count; ++Offset)
            if (FocusNode(FocusOrder[(Start + Count + (bNext ? Offset : -Offset)) % Count])) break;
        return FReply::Handled();
    }
    if (Button == EKeys::Gamepad_RightShoulder || Button == EKeys::Gamepad_LeftShoulder)
    {
        ScrollTo(FMath::Min(ScrollLimit(), ScrollOffset() + (Button == EKeys::Gamepad_RightShoulder ? 38.f : -38.f)));
        return FReply::Handled();
    }
    return SCompoundWidget::OnPreviewKeyDown(Geometry, Event);
}

FString SOpenUIView::VisibleWarning() const
{
    return WarningText->GetVisibility().IsVisible() ? WarningText->GetText().ToString() : FString();
}
