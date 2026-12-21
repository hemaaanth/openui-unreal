#include "OpenUIWorldTestHost.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "SOpenUIView.h"

namespace
{
constexpr auto WorldContexts = EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter;

struct FWorldFixture
{
    AActor* Stage = nullptr;
    UOpenUIWorldRenderer* Spatial = nullptr;
    UOpenUIView* Panel = nullptr;

    bool Init()
    {
        FString Library;
        if (!GEngine || !FFileHelper::LoadFileToString(Library,
            *FPaths::Combine(FPaths::ProjectContentDir(), TEXT("World/world-library.json")))) return false;
        for (const FWorldContext& Context : GEngine->GetWorldContexts())
        {
            if (!Context.World() || !Context.World()->IsGameWorld()) continue;
            Stage = Context.World()->SpawnActor<AActor>();
            break;
        }
        if (!Stage) return false;
        Spatial = NewObject<UOpenUIWorldRenderer>(Stage);
        Spatial->RegisterComponent();
        Panel = NewObject<UOpenUIView>(Stage);
        Panel->SetLibraryJson(Library);
        Spatial->AttachView(Panel);
        return true;
    }

    void Feed(const TCHAR* Source)
    {
        FTCHARToUTF8 Bytes(Source);
        Panel->PushBytes(MakeArrayView(reinterpret_cast<const uint8*>(Bytes.Get()), Bytes.Length()));
    }

    ~FWorldFixture()
    {
        if (Spatial) Spatial->AttachView(nullptr);
        if (Stage) Stage->Destroy();
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOpenUIWorldGrowth, "OpenUI.World.Growth", WorldContexts)
bool FOpenUIWorldGrowth::RunTest(const FString& Parameters)
{
    FWorldFixture Scene;
    if (!TestTrue(TEXT("Game world and library"), Scene.Init())) return false;
    auto* Spatial = Scene.Spatial;
    TestEqual(TEXT("Starts empty"), Spatial->BindingCount(), 0);
    Scene.Feed(TEXT("root = Stack([chart, flag])\nchart = BarChart([\"A1\",\"B2\"],[Series(\"Load\",[3"));
    auto* Chart = Spatial->FindBinding(TEXT("chart"));
    if (!TestTrue(TEXT("First digit spawned a bar"), Chart && Chart->BarAt(0))) return false;
    const auto First = TWeakObjectPtr<AActor>(Chart->BarAt(0));
    TestEqual(TEXT("First digit"), Chart->TargetAt(0), 3.);
    TestEqual(TEXT("Single binding"), Spatial->BindingCount(), 1);
    Scene.Feed(TEXT("2,18])])\nflag = Beacon(\"A1\",\"A1\",\"online\")\n"));
    TestEqual(TEXT("Added beacon"), Spatial->BindingCount(), 2);
    TestEqual(TEXT("Two bars"), Spatial->BarCount(), 2);
    TestTrue(TEXT("Same binding and actor"), Chart == Spatial->FindBinding(TEXT("chart")) &&
        First.IsValid() && Chart->BarAt(0) == First.Get());
    TestEqual(TEXT("Two digits"), Chart->TargetAt(0), 32.);
    Spatial->Advance(1.f);
    if (First.IsValid()) TestTrue(TEXT("Height reached target"), FMath::IsNearlyEqual(First->GetActorScale3D().Z, .32, .001));
    Scene.Feed(TEXT("chart = TextContent(\"done\")\n"));
    TestTrue(TEXT("Type change unbound the chart"), !Spatial->FindBinding(TEXT("chart")) && !First.IsValid());
    TestEqual(TEXT("Only the beacon remains"), Spatial->BindingCount(), 1);
    Scene.Panel->ResetStream();
    TestEqual(TEXT("Reset removes the beacon"), Spatial->BindingCount(), 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOpenUIWorldPlacement, "OpenUI.World.Placement", WorldContexts)
bool FOpenUIWorldPlacement::RunTest(const FString& Parameters)
{
    FWorldFixture Scene;
    if (!TestTrue(TEXT("Game world and library"), Scene.Init())) return false;
    auto* Spatial = Scene.Spatial;
    auto* Anchor = NewObject<UOpenUIAnchorComponent>(Scene.Stage);
    Anchor->AnchorName = TEXT("A1");
    Anchor->SetWorldLocation({40, 50, 60});
    Anchor->RegisterComponent();
    Spatial->RegisterAnchor(Anchor);
    Spatial->ChartPad = {300, 400, 500};
    const FString ChartSource = FString::Printf(
        TEXT("root = Stack([BarChart([\"A1\",\"Missing\",\"%s\"],[Series(\"Load\",[10,20,30])])])\n"),
        *FString::ChrN(NAME_SIZE, TEXT('X')));
    Scene.Feed(*ChartSource);
    const auto Root = Spatial->GetNode(TEXT("root"));
    if (!TestEqual(TEXT("One chart key"), Root.ChildKeys.Num(), 1)) return false;
    auto* Chart = Spatial->FindBinding(Root.ChildKeys[0]);
    if (!TestTrue(TEXT("Chart actors"), Chart && Chart->BarAt(0) && Chart->BarAt(1))) return false;
    Spatial->Advance(1.f);
    TestTrue(TEXT("Anchor base"), Chart->BarAt(0)->GetActorLocation().Equals(FVector(40,50,65), .01));
    TestTrue(TEXT("Pad fallback"), Chart->BarAt(1)->GetActorLocation().Equals(FVector(300,434,510), .01));
    TestTrue(TEXT("Overlong label uses pad"), Chart->BarAt(2) &&
        Chart->BarAt(2)->GetActorLocation().Equals(FVector(300,468,515), .01));
    Anchor->SetWorldLocation({22,33,44});
    Spatial->Advance(1.f);
    TestTrue(TEXT("Bar follows moving anchor"), Chart->BarAt(0)->GetActorLocation().Equals(FVector(22,33,49), .01));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOpenUIWorldFeedback, "OpenUI.World.Feedback", WorldContexts)
bool FOpenUIWorldFeedback::RunTest(const FString& Parameters)
{
    FWorldFixture Scene;
    if (!TestTrue(TEXT("Game world and library"), Scene.Init())) return false;
    auto* Spatial = Scene.Spatial;
    auto* Panel = Scene.Panel;
    auto* Body = NewObject<USceneComponent>(Scene.Stage);
    Scene.Stage->SetRootComponent(Body);
    Body->SetMobility(EComponentMobility::Movable);
    Body->RegisterComponent();
    auto* Radio = NewObject<UOpenUIAnchorComponent>(Scene.Stage);
    Radio->SetupAttachment(Body);
    Radio->AnchorName = TEXT("Drone");
    Radio->bMobileCallout = true;
    Radio->SetRelativeLocation({0,0,10});
    Radio->RegisterComponent();
    Spatial->RegisterAnchor(Radio);
    Spatial->RegisterBinding(TEXT("Button"), UOpenUIWorldTestHost::StaticClass());
    Panel->SetToolResult(TEXT("telemetry"), TEXT("{\"distance\":360,\"severity\":\"critical\"}"));
    FString Recording;
    if (!TestTrue(TEXT("World recording loaded"), FFileHelper::LoadFileToString(Recording,
        *FPaths::Combine(FPaths::ProjectContentDir(), TEXT("World/world.oui"))))) return false;
    const int32 Split = Recording.Find(TEXT("container cranes"));
    if (!TestTrue(TEXT("Tail still streaming"), Split > 0)) return false;
    Scene.Feed(*Recording.Left(Split));
    auto* Host = Cast<UOpenUIWorldTestHost>(Spatial->FindBinding(TEXT("dispatch")));
    auto* Metric = Spatial->FindBinding(TEXT("range"));
    const auto Control = Panel->SlateView()->FindNode(TEXT("dispatch"));
    const auto Readout = Panel->SlateView()->FindNode(TEXT("range"));
    if (!TestTrue(TEXT("HUD and world share live nodes"), Host && Host->bBound && Metric && Control && Readout)) return false;
    auto* Heading = Cast<UOpenUIWorldTestHost>(Spatial->FindBinding(TEXT("title")));
    TestTrue(TEXT("Registration in Update converges after the pass"),
        Host->bRegistrationDeferred && Host->Updates == 1 && Heading && Heading->bBound && Heading->Updates == 1);
    auto* Speech = Spatial->FindBinding(TEXT("log"));
    if (!TestTrue(TEXT("Mobile speech and metric"), Speech && Speech->ActorAt(0) && Metric->ActorAt(0) &&
        Spatial->IsMobileAnchor(Spatial->GetNode(TEXT("log")).Anchor))) return false;
    auto* Sign = Speech->ActorAt(0);
    TestTrue(TEXT("Callout on the alarm berth"), Spatial->GetNode(TEXT("alert")).Anchor == TEXT("D4"));
    const auto Prefix = UOpenUIWorldProperties::ReadString(Spatial->GetNode(TEXT("log")), TEXT("text"));
    TestTrue(TEXT("Partial speech at launch"), Prefix.TrimEnd().EndsWith(TEXT("Passing")));
    Host->Panel = Panel;
    Spatial->OnAction.AddDynamic(Host, &UOpenUIWorldTestHost::HandleAction);
    Panel->OnToAssistant.AddDynamic(Host, &UOpenUIWorldTestHost::HandleReport);
    TestEqual(TEXT("Initial alert"), Spatial->Alert, FString(TEXT("critical")));
    TestEqual(TEXT("Initial range"), Metric->TargetAt(0), 360.);
    Control->Click();
    TestTrue(TEXT("Dispatch reached the host"), Host->bMoving);
    TestEqual(TEXT("Gameplay updated the world"), Metric->TargetAt(0), 145.);
    double Value = -1;
    TestTrue(TEXT("Gameplay updated the HUD"), Readout->Props->TryGetNumberField(TEXT("value"), Value) && Value == 145.);
    const int32 Before = Host->Updates;
    Scene.Stage->SetActorLocation({21,32,43});
    Spatial->Advance(1.f / 30);
    TestTrue(TEXT("Speech and metric follow the actor between chunks"),
        Sign->GetActorLocation().Equals(FVector(21,32,53), .01) &&
        Metric->ActorAt(0)->GetActorLocation().Equals(FVector(21,32,53), .01));
    Scene.Feed(*Recording.Mid(Split));
    TestTrue(TEXT("Same speech actor receives the rest of the transmission"),
        Speech == Spatial->FindBinding(TEXT("log")) && Sign == Speech->ActorAt(0) &&
        UOpenUIWorldProperties::ReadString(Spatial->GetNode(TEXT("log")), TEXT("text")).EndsWith(TEXT("Line secured.")));
    TestEqual(TEXT("Unrelated text does not update the button"), Host->Updates, Before);
    Panel->SetToolResult(TEXT("telemetry"), TEXT("{\"distance\":0,\"severity\":\"resolved\"}"));
    TestEqual(TEXT("Resolved alert"), Spatial->Alert, FString(TEXT("resolved")));
    TestEqual(TEXT("World at destination"), Metric->TargetAt(0), 0.);
    TestTrue(TEXT("Same Slate readout at destination"), Readout == Panel->SlateView()->FindNode(TEXT("range")) &&
        Readout->Props->TryGetNumberField(TEXT("value"), Value) && Value == 0.);
    Control->Click();
    TestEqual(TEXT("Core emitted ToAssistant"), Host->Message, FString(TEXT("D4 inspected. Mooring secure.")));
    Panel->EndStream();
    TestEqual(TEXT("Resolved after end"), Spatial->Alert, FString(TEXT("resolved")));
    Spatial->RegisterBinding(TEXT("Button"), nullptr);
    TestFalse(TEXT("Removing registration unbinds its instance"), Host->bBound);
    return true;
}
#endif
