#include "OpenUIGlobeBindings.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "OpenUIView.h"
#include "SOpenUIView.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOpenUIGlobeTest, "OpenUI.World.Globe",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FOpenUIGlobeTest::RunTest(const FString& Parameters)
{
    const FString Data = FPaths::Combine(FPaths::ProjectContentDir(), TEXT("World"));
    FString Library;
    TArray<uint8> Stream;
    if (!TestTrue(TEXT("Globe library and recording"),
        FFileHelper::LoadFileToString(Library, *FPaths::Combine(Data, TEXT("globe-library.json"))) &&
        FFileHelper::LoadFileToArray(Stream, *FPaths::Combine(Data, TEXT("globe.oui"))) && Stream.Num() > 1325)) return false;
    AActor* Stage = nullptr;
    if (GEngine)
    {
        for (const FWorldContext& Context : GEngine->GetWorldContexts())
        {
            if (!Context.World() || !Context.World()->IsGameWorld()) continue;
            Stage = Context.World()->SpawnActor<AActor>();
            break;
        }
    }
    if (!TestTrue(TEXT("Game world"), Stage != nullptr)) return false;
    auto* Spatial = NewObject<UOpenUIWorldRenderer>(Stage);
    Spatial->RegisterComponent();
    auto* Panel = NewObject<UOpenUIView>(Stage);
    Panel->SetLibraryJson(Library);
    GlobeScene::Register(Spatial, Panel);
    ON_SCOPE_EXIT { Spatial->AttachView(nullptr); Stage->Destroy(); };

    // Stop at the end of Progress. The rest of the recording is still pending.
    constexpr int32 Split = 1325;
    Panel->PushBytes(MakeArrayView(Stream.GetData(), Split));
    Spatial->Advance(1.f);
    auto Actor = [Spatial](const TCHAR* Key) -> AActor*
    {
        const auto* Binding = Spatial->FindBinding(Key);
        return Binding ? Binding->ActorAt(0) : nullptr;
    };
    auto* Earth = Actor(TEXT("earth"));
    auto* Pin = Actor(TEXT("dkr"));
    auto* Relay = Actor(TEXT("hop"));
    auto* Trunk = Actor(TEXT("north"));
    if (!TestTrue(TEXT("Stream built the globe, stations and links"), Earth && Pin && Relay && Trunk &&
        Spatial->CountType(TEXT("GeoPin")) == 8 && Spatial->CountType(TEXT("RouteArc")) == 9)) return false;
    const auto Native = Panel->SlateView();
    const FVector Before = Pin->GetActorLocation();
    const FVector Local = Earth->GetActorTransform().InverseTransformPosition(Before);
    TestTrue(TEXT("The pin lies on the surface"), FMath::IsNearlyEqual(Local.Size(), 142., .01));
    TestTrue(TEXT("Relay starts visible"), !Relay->IsHidden());
    TestTrue(TEXT("Switch edit"), Native->SetControlValue(TEXT("filter"), TEXT("false")));
    TestTrue(TEXT("Only relay links hide"), Relay->IsHidden() && !Trunk->IsHidden());
    TestEqual(TEXT("Progress also reads the switch"),
        UOpenUIWorldProperties::ReadNumber(Spatial->GetNode(TEXT("load")), TEXT("value")), 3.);
    TestTrue(TEXT("Slider edit"), Native->SetControlValue(TEXT("bearing"), TEXT("54")));
    Spatial->Advance(1.f);
    TestTrue(TEXT("Rotation reached the streamed target"), FMath::IsNearlyEqual(Earth->GetActorRotation().Yaw, 54., .01));
    TestTrue(TEXT("Pin moved with the sphere"), !Pin->GetActorLocation().Equals(Before, .01) &&
        Pin->GetActorLocation().Equals(Earth->GetActorTransform().TransformPosition(Local), .01));
    TestTrue(TEXT("Arc shares the rotation"), Trunk->GetAttachParentActor() == Earth &&
        FMath::IsNearlyEqual(Trunk->GetActorRotation().Yaw, 54., .01));
    Panel->PushBytes(MakeArrayView(Stream.GetData() + Split, Stream.Num() - Split));
    Panel->EndStream();
    TestTrue(TEXT("Same actors and filter after the tail"), Actor(TEXT("earth")) == Earth &&
        Actor(TEXT("dkr")) == Pin && Actor(TEXT("hop")) == Relay && Relay->IsHidden());
    TestTrue(TEXT("Restore relay links"), Native->SetControlValue(TEXT("filter"), TEXT("true")) && !Relay->IsHidden());
    return true;
}
#endif
