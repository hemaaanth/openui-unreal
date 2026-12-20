#include "Misc/AutomationTest.h"
#include "Containers/StringConv.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "SOpenUIView.h"
#include "Framework/Application/SlateApplication.h"
#include "Input/Events.h"
#include "InputCoreTypes.h"
#include "Framework/Text/TextLayout.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Widgets/Input/SEditableText.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SVirtualWindow.h"

namespace
{
constexpr auto TestContexts = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext |
                              EAutomationTestFlags::EngineFilter;

const TCHAR* FirstHalf = TEXT("$name = \"\"\n")
    TEXT("root = Stack([send, box, table, rest])\n")
    TEXT("send = Button(\"Send\", @ToAssistant(\"Send update\"))\n")
    TEXT("box = Input(\"name\", \"Type\", \"text\", null, $name)\n")
    TEXT("table = Table([Col(\"Times\", [\"1\",\"2\",\"3\",\"4\",\"5\",\"6\",\"7\",\"8\",\"9\"])])\n");
const TCHAR* LastHalf = TEXT("rest = Card([CardHeader(\"Incoming\"), TextContent(\"A longer answer is still arriving. ")
    TEXT("The pilot will call the team with new information as soon as the next watch begins. The next briefing is tomorrow.\")])\n");

struct FOpenUIFixture
{
    TSharedPtr<SOpenUIView> View;
    TSharedPtr<SVirtualWindow> Window;
    TSharedPtr<SWidget> Previous;
    FString EventType, Message;
    TSharedPtr<FJsonObject> LastEvent;

    bool Init(FAutomationTestBase& Test)
    {
        FString Library;
        if (!FSlateApplication::IsInitialized() || !FFileHelper::LoadFileToString(Library,
            *FPaths::Combine(FPaths::ProjectContentDir(), TEXT("Data/demo-library.json"))))
        {
            Test.AddError(TEXT("OpenUI tests require Slate and Content/Data/demo-library.json"));
            return false;
        }
        Previous = FSlateApplication::Get().GetKeyboardFocusedWidget();
        View = SNew(SOpenUIView).LibraryJson(Library)
            .OnHostEvent_Lambda([this](const FString& Kind, const TSharedPtr<FJsonObject>& Event)
            {
                EventType = Kind;
                LastEvent = Event;
                Event->TryGetStringField(TEXT("humanFriendlyMessage"), Message);
            });
        Window = SNew(SVirtualWindow).Size(FVector2D(900, 340));
        Window->SetIsFocusable(true);
        Window->SetContent(View.ToSharedRef());
        FSlateApplication::Get().RegisterVirtualWindow(Window.ToSharedRef());
        return true;
    }

    ~FOpenUIFixture()
    {
        if (!Window) return;
        auto& App = FSlateApplication::Get();
        App.ClearKeyboardFocus();
        App.UnregisterVirtualWindow(Window.ToSharedRef());
        if (Previous) App.SetKeyboardFocus(Previous);
    }

    void Layout()
    {
        Window->SlatePrepass(1.f);
        View->GetScroller()->Tick(FGeometry::MakeRoot(FVector2f(820, 300), FSlateLayoutTransform()),
            FSlateApplication::Get().GetCurrentTime(), 1.f / 30);
    }

    void Feed(const TCHAR* Text)
    {
        FTCHARToUTF8 Bytes(Text);
        View->PushChunk(MakeArrayView(reinterpret_cast<const uint8*>(Bytes.Get()), Bytes.Length()));
        Layout();
    }

    void Press(const FKey& Key)
    {
        auto& App = FSlateApplication::Get();
        const FKeyEvent Event(Key, FModifierKeysState(), 0u, false, 0, 0);
        App.ProcessKeyDownEvent(Event);
        App.ProcessKeyUpEvent(Event);
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOpenUIContinuity, "OpenUI.Stream.Continuity", TestContexts)
bool FOpenUIContinuity::RunTest(const FString&)
{
    FOpenUIFixture Fixture;
    if (!Fixture.Init(*this)) return false;
    const auto View = Fixture.View;
    Fixture.Feed(FirstHalf);
    const auto Button = View->FindNode(TEXT("send"));
    const auto Input = View->FindNode(TEXT("box"));
    const auto Root = View->FindNode(TEXT("root"));
    if (!TestTrue(TEXT("Initial controls exist"), Button && Input && Root && Input->FocusTarget && Button->FocusTarget)) return false;
    if (!TestTrue(TEXT("Button takes focus"), View->FocusNode(TEXT("send"), false))) return false;
    const auto ButtonTarget = Button->FocusTarget;
    Fixture.Press(EKeys::Gamepad_DPad_Down);
    Fixture.Layout();
    const auto Editor = StaticCastSharedPtr<SEditableText>(Input->FocusTarget);
    if (!TestTrue(TEXT("D-pad moves focus to editor"), Editor->HasKeyboardFocus())) return false;
    for (TCHAR Ch : FString(TEXT("Jo")))
        FSlateApplication::Get().ProcessKeyCharEvent(FCharacterEvent(Ch, FModifierKeysState(), 0u, false));
    Editor->GoTo(FTextLocation(0, 1));
    TestEqual(TEXT("Typed with Slate"), Editor->GetText().ToString(), FString(TEXT("Jo")));
    TestEqual(TEXT("Caret inside text"), Editor->GetSelection().GetEnd().GetOffset(), 1);
    View->ScrollTo(47);
    Fixture.Layout();
    const float InitialOffset = View->ScrollOffset();
    if (!TestTrue(TEXT("Scroll is visible after layout"), InitialOffset > 0.f &&
        View->ScrollLimit() >= InitialOffset && View->GetScroller()->GetViewOffsetFraction() > 0.f)) return false;

    FTCHARToUTF8 Tail(LastHalf);
    for (int32 I = 0; I < Tail.Length(); ++I)
    {
        View->PushChunk(MakeArrayView(reinterpret_cast<const uint8*>(Tail.Get()) + I, 1));
        Fixture.Layout();
        if (View->FindNode(TEXT("send")) != Button || View->FindNode(TEXT("box")) != Input ||
            View->FindNode(TEXT("root")) != Root || ButtonTarget != Button->FocusTarget || Editor != Input->FocusTarget ||
            !Editor->HasKeyboardFocus() || Editor->GetText().ToString() != TEXT("Jo") ||
            Editor->GetSelection().GetEnd().GetOffset() != 1 || !FMath::IsNearlyEqual(View->ScrollOffset(), InitialOffset) ||
            View->GetScroller()->GetViewOffsetFraction() <= 0.f)
        {
            AddError(FString::Printf(TEXT("Control identity, focus, text, caret or scroll changed at byte %d"), I));
            return false;
        }
    }
    View->EndStream();
    Fixture.Layout();
    TestTrue(TEXT("Late child arrived"), View->FindNode(TEXT("rest")).IsValid());
    TestTrue(TEXT("Focus survives end"), Editor->HasKeyboardFocus());
    TestEqual(TEXT("Caret survives end"), Editor->GetSelection().GetEnd().GetOffset(), 1);
    TestEqual(TEXT("Scroll survives end"), View->ScrollOffset(), InitialOffset);
    View->FocusNode(TEXT("send"), false);
    Fixture.Press(EKeys::Gamepad_FaceButton_Bottom);
    const TSharedPtr<FJsonObject>* State = nullptr;
    FString Stored;
    TestTrue(TEXT("Core received typed value"), Fixture.LastEvent &&
        Fixture.LastEvent->TryGetObjectField(TEXT("formState"), State) &&
        (*State)->TryGetStringField(TEXT("$name"), Stored) && Stored == TEXT("Jo"));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOpenUIButton, "OpenUI.Stream.Button", TestContexts)
bool FOpenUIButton::RunTest(const FString&)
{
    FOpenUIFixture Fixture;
    if (!Fixture.Init(*this)) return false;
    Fixture.Feed(FirstHalf);
    const auto Button = Fixture.View->FindNode(TEXT("send"));
    if (!TestTrue(TEXT("Button takes focus"), Button && Fixture.View->FocusNode(TEXT("send"), false))) return false;
    FTCHARToUTF8 Tail(LastHalf);
    for (int32 I = 0; I < Tail.Length(); ++I)
    {
        Fixture.View->PushChunk(MakeArrayView(reinterpret_cast<const uint8*>(Tail.Get()) + I, 1));
        Fixture.Layout();
        if (!TestTrue(TEXT("Button keeps focus"), Button->FocusTarget->HasKeyboardFocus())) return false;
    }
    Fixture.Press(EKeys::Gamepad_FaceButton_Bottom);
    TestEqual(TEXT("Action"), Fixture.EventType, FString(TEXT("continue_conversation")));
    TestEqual(TEXT("Message"), Fixture.Message, FString(TEXT("Send update")));
    Fixture.View->Reset();
    Fixture.Feed(FirstHalf);
    TestTrue(TEXT("Reset recreates the same keys"), Fixture.View->FindNode(TEXT("send")).IsValid());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOpenUIUnknown, "OpenUI.Stream.Unknown", TestContexts)
bool FOpenUIUnknown::RunTest(const FString&)
{
    FOpenUIFixture Fixture;
    if (!Fixture.Init(*this)) return false;
    Fixture.Feed(TEXT("root = Stack([bad])\nbad = Ghost(\"test\")\n"));
    Fixture.View->EndStream();
    TestTrue(TEXT("Visible placeholder names the unknown statement"), Fixture.View->VisibleWarning().Contains(TEXT("bad")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOpenUIRecovery, "OpenUI.Stream.Recovery", TestContexts)
bool FOpenUIRecovery::RunTest(const FString&)
{
    FOpenUIFixture Fixture;
    if (!Fixture.Init(*this)) return false;
    TArray<uint8> Data;
    if (!TestTrue(TEXT("Recovery stream loaded"), FFileHelper::LoadFileToArray(Data,
        *FPaths::Combine(FPaths::ProjectContentDir(), TEXT("Data/streams/recovery.oui"))))) return false;
    for (const uint8 Byte : Data) Fixture.View->PushChunk(MakeArrayView(&Byte, 1));
    Fixture.View->EndStream();
    const auto Update = Fixture.View->FindNode(TEXT("update"));
    FString Text;
    TestTrue(TEXT("Recovered text"), Update && Update->Props->TryGetStringField(TEXT("text"), Text) &&
        Text.StartsWith(TEXT("Radio check complete.")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOpenUIHero, "OpenUI.Stream.Hero", TestContexts)
bool FOpenUIHero::RunTest(const FString&)
{
    FOpenUIFixture Fixture;
    if (!Fixture.Init(*this)) return false;
    TArray<uint8> Data;
    if (!TestTrue(TEXT("Hero stream loaded"), FFileHelper::LoadFileToArray(Data,
        *FPaths::Combine(FPaths::ProjectContentDir(), TEXT("Data/streams/hero.oui"))))) return false;
    const auto View = Fixture.View;
    auto& App = FSlateApplication::Get();
    for (int32 Offset = 0; Offset < Data.Num(); Offset += 3)
    {
        const int32 Frame = 45 + Offset / 3;
        View->PushChunk(MakeArrayView(Data.GetData() + Offset, FMath::Min(3, Data.Num() - Offset)));
        if (Frame == 427) App.SetKeyboardFocus(View);
        if (Frame == 665 || Frame == 716 || Frame == 746) Fixture.Press(EKeys::Gamepad_DPad_Down);
        if (Frame == 674)
        {
            if (!TestEqual(TEXT("Contact focus"), View->FocusedKey(), FString(TEXT("operator")))) return false;
            for (TCHAR Ch : FString(TEXT("Ari Park")))
                App.ProcessKeyCharEvent(FCharacterEvent(Ch, FModifierKeysState(), 0u, false));
        }
        if (Frame == 729 || Frame == 777) Fixture.Press(EKeys::Gamepad_FaceButton_Bottom);
        Fixture.Layout();
    }
    View->EndStream();
    TestEqual(TEXT("Button focus"), View->FocusedKey(), FString(TEXT("send")));
    TestEqual(TEXT("Handoff"), Fixture.Message, FString(TEXT("Draft a shift handoff from this briefing.")));
    const TSharedPtr<FJsonObject>* State = nullptr;
    if (!TestTrue(TEXT("Form state"), Fixture.LastEvent && Fixture.LastEvent->TryGetObjectField(TEXT("formState"), State))) return false;
    const TSharedPtr<FJsonObject>* Handoff = nullptr;
    if (!TestTrue(TEXT("Form scope"), (*State)->TryGetObjectField(TEXT("handoff"), Handoff))) return false;
    auto ReadField = [Handoff](const TCHAR* Name)
    {
        const TSharedPtr<FJsonObject>* Field = nullptr;
        FString Value;
        if ((*Handoff)->TryGetObjectField(Name, Field)) (*Field)->TryGetStringField(TEXT("value"), Value);
        return Value;
    };
    TestEqual(TEXT("Contact binding"), ReadField(TEXT("contact")), FString(TEXT("Ari Park")));
    TestEqual(TEXT("Watch binding"), ReadField(TEXT("shift")), FString(TEXT("day")));
    return true;
}
#endif
