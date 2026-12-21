#include "OpenUIHarbour.h"
#include "OpenUIView.h"
#include "OpenUIWorldRenderer.h"
#include "SOpenUIView.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Scene.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "Input/Events.h"
#include "InputCoreTypes.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Serialization/JsonSerializer.h"
#include "Styling/CoreStyle.h"
#include "UnrealClient.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace Harbour
{
    const FLinearColor Hull(.105f, .17f, .25f), Foam(.75f, .84f, .86f), Ink(.012f, .024f, .049f);
    const FLinearColor Copper(.83f, .32f, .06f), Ice(.025f, .59f, .95f);
    const FVector Base(-80, -117, 113);
    constexpr float Step = 1.f / 30.f;

    double Ease(double T)
    {
        T = FMath::Clamp(T, 0., 1.);
        return T * T * (3. - 2. * T);
    }

    FVector RoutePoint(const FVector& To, double Progress)
    {
        return FMath::Lerp(Base, To, Progress) - FVector(38 * FMath::Sin(PI * Progress), 0, 0);
    }

    void Press(const FKey& Button)
    {
        auto& App = FSlateApplication::Get();
        const FKeyEvent Event(Button, FModifierKeysState(), 0u, false, 0, 0);
        App.ProcessKeyDownEvent(Event);
        App.ProcessKeyUpEvent(Event);
    }
}

AOpenUIHarbour::AOpenUIHarbour()
{
    PrimaryActorTick.bCanEverTick = true;
    Spatial = CreateDefaultSubobject<UOpenUIWorldRenderer>(TEXT("WorldRenderer"));
}

void AOpenUIHarbour::BeginPlay()
{
    Super::BeginPlay();
    FParse::Value(FCommandLine::Get(), TEXT("OpenUIFrames="), FramesDir);
    FParse::Value(FCommandLine::Get(), TEXT("OpenUIFrameCount="), FrameCount);
    const FString Data = FPaths::Combine(FPaths::ProjectContentDir(), TEXT("World"));
    FString Library;
    if (!GetWorld()->GetGameViewport() ||
        !FFileHelper::LoadFileToString(Library, *FPaths::Combine(Data, TEXT("world-library.json"))) ||
        !FFileHelper::LoadFileToArray(Recording, *FPaths::Combine(Data, TEXT("world.oui"))) || Recording.IsEmpty())
    {
        UE_LOG(LogTemp, Error, TEXT("OPENUI_WORLD missing recording, library or viewport"));
        FPlatformMisc::RequestExit(false);
        return;
    }
    Surface = LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    BuildTable();
    BuildDrone();
    View = NewObject<UOpenUIView>(this);
    View->SetLibraryJson(Library);
    View->OnToAssistant.AddDynamic(this, &AOpenUIHarbour::Report);
    Spatial->SetComponentTickEnabled(false);
    Spatial->ChartPad = FVector(-10, -150, 112);
    Spatial->AttachView(View);
    Spatial->OnAction.AddDynamic(this, &AOpenUIHarbour::Dispatch);
    Telemetry(360);

    Hud = SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
    [
        SNew(SBox).WidthOverride(1920).HeightOverride(1080)
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1)[SNew(SBox)]
            + SHorizontalBox::Slot().AutoWidth().Padding(0, 30, 30, 30)
            [
                SNew(SBox).WidthOverride(380)
                [
                    SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
                    [
                        SNew(SBox).WidthOverride(505).HeightOverride(1250)
                        [
                            SNew(SVerticalBox)
                            + SVerticalBox::Slot().AutoHeight()
                            [
                                SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")))
                                .BorderBackgroundColor(FLinearColor(.015f, .075f, .11f)).Padding(FMargin(32, 18))
                                [
                                    SAssignNew(Status, STextBlock).Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 15))
                                    .ColorAndOpacity(FLinearColor(.31f, .94f, .93f))
                                ]
                            ]
                            + SVerticalBox::Slot().FillHeight(1)[View->TakeWidget()]
                        ]
                    ]
                ]
            ]
        ]
    ];
    GetWorld()->GetGameViewport()->AddViewportWidgetContent(Hud.ToSharedRef(), 10);
    Camera = GetWorld()->SpawnActor<ACameraActor>();
    if (Camera)
    {
        auto* Lens = Camera->GetCameraComponent();
        Lens->SetFieldOfView(54);
        Lens->SetConstraintAspectRatio(false);
        Lens->SetPostProcessBlendWeight(1.f);
        auto& Post = Lens->PostProcessSettings;
        Post.bOverride_AutoExposureMethod = true;
        Post.AutoExposureMethod = AEM_Manual;
        Post.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
        Post.AutoExposureApplyPhysicalCameraExposure = false;
        Post.bOverride_AutoExposureBias = true;
        Post.AutoExposureBias = 0.f;
        Post.bOverride_BloomIntensity = true;
        Post.BloomIntensity = .65f;
        Post.bOverride_BloomThreshold = true;
        Post.BloomThreshold = .6f;
        UpdateScene();
        if (auto* PC = GetWorld()->GetFirstPlayerController()) PC->SetViewTarget(Camera);
    }
}

void AOpenUIHarbour::BuildTable()
{
    using namespace Harbour;
    auto* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
    auto* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    auto Shape = [&](FVector At, FVector Size, FLinearColor Tint, double Yaw = 0., bool bRound = false)
    {
        auto* Mesh = NewObject<UStaticMeshComponent>(this);
        Mesh->SetMobility(EComponentMobility::Movable);
        Mesh->SetStaticMesh(bRound ? Cylinder : Cube);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetWorldLocationAndRotation(At, FRotator(0, Yaw, 0));
        Mesh->SetWorldScale3D(Size / 100.);
        if (auto* Mat = Mesh->CreateDynamicMaterialInstance(0, Surface)) Mat->SetVectorParameterValue(TEXT("Color"), Tint);
        Mesh->RegisterComponent();
        return Mesh;
    };
    auto Anchor = [&](FName Name, FVector At)
    {
        auto* Pin = NewObject<UOpenUIAnchorComponent>(this);
        Pin->AnchorName = Name;
        Pin->SetWorldLocation(At);
        Pin->RegisterComponent();
    };
    auto Outline = [&](FVector At, FVector Size)
    {
        auto* Edge = NewObject<UStaticMeshComponent>(this);
        Edge->SetStaticMesh(Cube);
        Edge->SetMobility(EComponentMobility::Movable);
        Edge->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Edge->SetWorldLocation(At);
        Edge->SetWorldScale3D(Size / 100.);
        Edge->SetCastShadow(false);
        Edge->RegisterComponent();
        Spatial->Illuminate(Edge, Ice * .58f);
    };
    // Dark observation gallery. The inset table is 4.2 metres wide.
    Shape({0,0,-5}, {1650,1650,10}, Ink);
    Shape({475,0,260}, {30,1600,520}, Hull);
    for (int32 I = -13; I <= 13; ++I)
    {
        Shape({450, I*52., 245}, {20, 4, 490}, Ink);
        Shape({0, I*52., .1}, {1500, .9, .2}, Hull);
    }
    for (int32 S : {-1,1})
    {
        Shape({0,S*480.,260}, {1300,12,520}, Hull);
        for (int32 I = -6; I <= 6; ++I)
            Shape({I*64.,S*468.,240}, {4,12,480}, Ink);
        Outline({0,S*461.,158}, {888,2,2});
        Outline({0,S*461.,263}, {888,2,2});
        Shape({178,S*360.,40}, {300,100,80}, Hull);
        Shape({178,S*360.,82}, {306,108,4}, Ink);
        Shape({186,S*360.,87}, {250,9,6}, Copper);
        Shape({0,S*144.,42}, {177,33,84}, Hull);
    }
    Shape({0,0,83}, {291,435,18}, Hull);
    Shape({0,0,94}, {286,430,7}, Ink);
    Shape({0,0,98}, {270,415,4}, {.008f,.052f,.085f});
    for (int32 S : {-1,1})
    {
        Shape({S*139.,0,99}, {8,430,7}, Hull);
        Shape({0,S*211.,99}, {270,8,7}, Hull);
    }
    for (int32 I = -9; I <= 9; ++I)
    {
        Shape({-139,I*21.,102.6}, {4,1,.3}, Foam);
    }
    for (int32 I = -14; I <= 14; ++I)
        Shape({-76,I*12.,100.4}, {.7,5,.2}, Hull);
    Shape({114,0,104}, {40,410,8}, Hull);
    Shape({94,0,108.5}, {2,410,1}, Copper);
    Anchor(TEXT("Ribbon"), {112,-141,133});
    Anchor(TEXT("Quay"), {-120,25,102});
    const TCHAR* Codes[] = {TEXT("A1"), TEXT("B2"), TEXT("C3"), TEXT("D4")};
    for (int32 I = 0; I < 4; ++I)
    {
        const double Y = -147. + 98 * I;
        Anchor(FName(Codes[I]), {14,Y,113});
        Shape({30,Y,106}, {129,33,12}, Hull);
        Shape({30,Y,112.4}, {129,32,.8}, {.29f,.36f,.41f});
        Shape({-34,Y,109}, {2,33,8}, Copper);
        for (int32 S : {-1,1})
        {
            Outline({30,Y+S*14,113.3}, {126,.9,.45});
            for (int32 J = 0; J < 4; ++J)
                Shape({-22.+J*33,Y+S*17,108}, {6,3,9}, Ink);
        }
        // Cargo stacks and a rail gantry on each finger pier.
        for (int32 J = 0; J < 5; ++J)
        {
            const double X = 101. + (J%2)*13;
            Shape({X,Y-28.+J*14,115}, {10,12,14}, (I+J)%3 ? Ink : Copper);
            Shape({X,Y-28.+J*14,122.2}, {9,11,.5}, Hull);
        }
        for (int32 S : {-1,1})
        {
            Shape({68,Y+S*13,128}, {4,4,31}, Copper);
            Shape({68,Y+S*13,143}, {8,6,4}, Ink);
        }
        Shape({68,Y+11,146}, {5,60,4}, Copper);
        Shape({68,Y-14,149}, {7,12,5}, Foam);
        Shape({68,Y+34,136}, {.7,.7,17}, Ink);
        // Tapered bows, wheelhouses, bridge windows and deck cargo.
        const double Lane = Y + 34;
        const double X = -8 + 9 * I;
        Shape({X,Lane,104}, {61,17,7}, Ink);
        Shape({X-30,Lane,104}, {13,13,7}, Ink, 45);
        Shape({X,Lane,108}, {57,15,2}, Foam);
        Shape({X+20,Lane,113}, {11,15,9}, Foam);
        Shape({X+20,Lane,116}, {12,16,3}, Ink);
        Shape({X+20,Lane,119}, {12,17,2}, Foam);
        for (int32 J = 0; J < 3; ++J)
            Shape({X-19+J*11,Lane,112}, {10,13,7}, J == 1 ? Copper : Hull);
    }
    Shape(Base-FVector(0,0,7), {61,61,11}, Ink, 0, true);
    // Recess the pad rim under a dark ring. The landing surface stays at Base.Z.
    Shape(Base-FVector(0,0,1.25), {56,56,1.5}, Copper, 0, true);
    Shape(Base-FVector(0,0,.4), {48,48,.4}, Ink, 0, true);
    Shape(Base-FVector(0,0,.15), {44,44,.3}, Copper, 0, true);
    for (int32 I = 0; I < 3; ++I)
    {
        auto* Strip = NewObject<UStaticMeshComponent>(this);
        Strip->SetStaticMesh(Cube);
        Strip->SetMobility(EComponentMobility::Movable);
        Strip->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Strip->SetWorldLocation(I ? FVector(439,0,60+I*103.) : FVector(-146,0,87));
        Strip->SetWorldScale3D(I ? FVector(.025,13,.035) : FVector(.02,4.24,.022));
        Strip->RegisterComponent();
        Trim.Add(Strip);
    }
    KeyLight = NewObject<URectLightComponent>(this);
    auto* Key = KeyLight.Get();
    Key->SetMobility(EComponentMobility::Movable);
    Key->SetWorldLocation({-140,-175,436});
    Key->SetWorldRotation(FVector(140,175,-336).Rotation());
    Key->SetIntensityUnits(ELightUnits::Candelas);
    Key->SetIntensity(106);
    Key->SetSourceWidth(146);
    Key->SetSourceHeight(84);
    Key->SetAttenuationRadius(900);
    Key->SetLightColor({.82f,.91f,1.f});
    Key->SetCastShadows(true);
    Key->RegisterComponent();
    Wave = NewObject<UPointLightComponent>(this);
    Wave->SetMobility(EComponentMobility::Movable);
    Wave->SetIntensityUnits(ELightUnits::Candelas);
    Wave->SetAttenuationRadius(172);
    Wave->SetLightColor({.01f, 1.f, .88f});
    Wave->SetIntensity(0);
    Wave->SetCastShadows(false);
    Wave->RegisterComponent();
    for (FVector At : {FVector(35,205,234), FVector(255,0,184), FVector(-170,-153,155),
                       FVector(310,-340,192), FVector(310,340,192)})
    {
        auto* Lamp = NewObject<UPointLightComponent>(this);
        Lamp->SetMobility(EComponentMobility::Movable);
        Lamp->SetWorldLocation(At);
        Lamp->SetIntensityUnits(ELightUnits::Candelas);
        Lamp->SetSourceRadius(24);
        Lamp->SetIntensity(55);
        Lamp->SetAttenuationRadius(640);
        Lamp->SetCastShadows(false);
        Lamp->RegisterComponent();
        Wash.Add(Lamp);
    }
}

void AOpenUIHarbour::BuildDrone()
{
    using namespace Harbour;
    Drone = GetWorld()->SpawnActor<AActor>();
    if (!Drone) return;
    auto* Body = NewObject<USceneComponent>(Drone);
    Drone->SetRootComponent(Body);
    Body->SetMobility(EComponentMobility::Movable);
    Body->RegisterComponent();
    Drone->SetActorLocation(Base);
    Drone->SetActorScale3D(FVector(1.6));
    auto* Radio = NewObject<UOpenUIAnchorComponent>(Drone);
    Radio->SetupAttachment(Body);
    Radio->SetRelativeLocation({0,0,6});
    Radio->AnchorName = TEXT("Drone");
    Radio->bMobileCallout = true;
    Radio->RegisterComponent();
    auto* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
    auto* Disk = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    auto Part = [&](FVector Offset, FVector Size, FLinearColor Tint, bool bRound = false, bool bGlow = false)
    {
        auto* Mesh = NewObject<UStaticMeshComponent>(Drone);
        Mesh->SetMobility(EComponentMobility::Movable);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetStaticMesh(bRound ? Disk : Cube);
        Mesh->SetupAttachment(Body);
        Mesh->SetRelativeLocation(Offset);
        Mesh->SetRelativeScale3D(Size / 100.);
        if (bGlow) Spatial->Illuminate(Mesh, Tint);
        else if (auto* Mat = Mesh->CreateDynamicMaterialInstance(0, Surface)) Mat->SetVectorParameterValue(TEXT("Color"), Tint);
        Mesh->RegisterComponent();
    };
    Part({0,0,5}, {11,20,7}, Foam);
    Part({0,8,5}, {12,6,4}, Ink);
    Part({0,11,5}, {6,1,1}, Ice * 4.f, false, true);
    for (int32 I : {-1,1})
    {
        Part({I*4.,0,1}, {1,17,2}, Ink);
        Part({0,I*7.,6}, {24,3,2}, Ink);
        for (int32 J : {-1,1})
        {
            Part({J*12.,I*7.,7}, {11,11,4}, Ink, true);
            Part({J*12.,I*7.,9}, {11,11,1}, Copper * 3.f, true, true);
            Part({J*12.,I*7.,10}, {8,8,1}, Hull, true);
            Part({J*12.,I*7.,11}, {3,3,1}, Foam, true);
        }
    }
    Searchlight = NewObject<USpotLightComponent>(Drone);
    Searchlight->SetupAttachment(Body);
    Searchlight->SetMobility(EComponentMobility::Movable);
    Searchlight->SetRelativeLocation({0,0,-1});
    Searchlight->SetRelativeRotation(FRotator(-90,0,0));
    Searchlight->SetInnerConeAngle(14);
    Searchlight->SetOuterConeAngle(29);
    Searchlight->SetIntensityUnits(ELightUnits::Candelas);
    Searchlight->SetLightColor({.54f,.93f,1.f});
    Searchlight->SetIntensity(0);
    Searchlight->SetAttenuationRadius(156);
    Searchlight->SetCastShadows(true);
    Searchlight->RegisterComponent();

    for (int32 I = 0; I < 48; ++I)
    {
        auto* Trace = NewObject<UStaticMeshComponent>(this);
        Trace->SetStaticMesh(Cube);
        Trace->SetMobility(EComponentMobility::Movable);
        Trace->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Trace->SetCastShadow(false);
        Trace->SetVisibility(false);
        Trace->RegisterComponent();
        Spatial->Illuminate(Trace, FLinearColor(.01f,1.45f,.73f));
        Route.Add(Trace);
    }
}

void AOpenUIHarbour::UpdateScene()
{
    using namespace Harbour;
    Alarm = FMath::FInterpTo(Alarm, Spatial->Alert == TEXT("critical") ? 1.f : 0.f, Step, 2.1f);
    // Keep the ambient light cool. Only the watched berth flashes red.
    KeyLight->SetIntensity(106.f - Alarm * 69.f);
    for (const auto& Strip : Trim) Spatial->Illuminate(Strip, Ice * (.69f - .47f * Alarm));
    for (const auto& Lamp : Wash)
    {
        Lamp->SetLightColor(Ice);
        Lamp->SetIntensity(31.f - 19.f * Alarm);
    }
    if (Spatial->Alert == TEXT("resolved")) Sweep = FMath::Min(1.f, Sweep + Step / 1.8f);
    Wave->SetWorldLocation(Spatial->ResolveAnchor(TEXT("D4")) + FVector(0, -358. * Sweep, 54));
    Wave->SetIntensity(28.f * FMath::Sin(PI * Sweep) * FMath::Sin(PI * Sweep));
    if (!Camera) return;
    const double T = FMath::Clamp(Frame / 1170., 0., 1.);
    const double FlightFrame = LaunchFrame < 0 ? 0. : Frame - LaunchFrame;
    const double Chase = Ease(FlightFrame / 115.) * (1. - Ease((FlightFrame - 165.) / 187.));
    const double Heading = .42 * FMath::Cos(T * 3.89) + .86 * Ease(FlightFrame / 232.)
        - .36 * Ease((FlightFrame - 225.) / 155.);
    const FVector Front(FMath::Cos(Heading), FMath::Sin(Heading), 0);
    const FVector Right(-Front.Y, Front.X, 0);
    // Push toward D4 on alarm. Pull wide before takeoff so the launch pad
    // stays inside the left edge, then follow the last leg of the flight.
    Dolly = FMath::FInterpConstantTo(Dolly, Spatial->Alert == TEXT("critical") ? 1.f : 0.f, Step, .53f);
    const double Push = Ease(Dolly) * (1. - .94 * Ease((Frame - 708.) / 78.) + .18 * Ease((FlightFrame - 118.) / 90.));
    const double Pitch = .61 + .075 * FMath::Sin(T * 4.) - .072 * Push - .22 * Chase;
    const double Distance = 623. - 36. * FMath::Sin(T * PI) - 49. * Push - 32. * Chase + 75. * (1. - Ease(Frame / 155.));
    const FVector Center = FVector(0, 0, 124) + (Spatial->ResolveAnchor(TEXT("D4")) - FVector(0,0,113)) * (.11 * Push);
    const FVector Aim = Center + Right * (Distance * .112);
    const FVector Eye = Aim - Front * (Distance * FMath::Cos(Pitch)) + FVector(0,0, Distance * FMath::Sin(Pitch));
    Camera->SetActorLocationAndRotation(Eye, (Aim - Eye).Rotation());
}

void AOpenUIHarbour::FeedRecording()
{
    // Replay the recorded byte ranges more slowly over the chart samples.
    struct FCue { int32 At; int32 Bytes; };
    const FCue Cues[] = {
        {23,0}, {92,210}, {155,239}, {274,446}, {303,516}, {411,530}, {447,645},
        {565,671}, {636,836}, {657,902}, {690,960}, {746,1161}, {787,1213},
        {1011,1307}, {1060,Recording.Num()}
    };
    if (Frame <= Cues[0].At || Position >= Recording.Num()) return;
    int32 Until = Recording.Num();
    for (int32 I = 1; I < static_cast<int32>(UE_ARRAY_COUNT(Cues)); ++I)
    {
        const auto& Start = Cues[I - 1];
        const auto& End = Cues[I];
        if (Frame > End.At) continue;
        Until = Start.Bytes + (End.Bytes - Start.Bytes) * (Frame - Start.At) / (End.At - Start.At);
        break;
    }
    Until = FMath::Min(Until, Recording.Num());
    if (Until <= Position) return;
    View->PushBytes(MakeArrayView(Recording.GetData() + Position, Until - Position));
    Position = Until;
    if (Position == Recording.Num()) View->EndStream();
}

void AOpenUIHarbour::Dispatch(const FString& Action, const FString& EventJson)
{
    if (Action != TEXT("Dispatch") || LaunchFrame >= 0 || !Drone) return;
    TSharedPtr<FJsonObject> Data;
    const TSharedPtr<FJsonObject>* Params = nullptr;
    FString Target;
    if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(EventJson), Data) || !Data ||
        !Data->TryGetObjectField(TEXT("params"), Params) || !(*Params)->TryGetStringField(TEXT("anchor"), Target)
        || Target != TEXT("D4")) return;
    LaunchFrame = Frame;
    Landing = Spatial->ResolveAnchor(FName(*Target)) + FVector(-37, -8, 0);
    UE_LOG(LogTemp, Display, TEXT("OPENUI_WORLD_ACTION Dispatch frame=%d bytes=%d target=%s"), Frame, Position, *Target);
}

void AOpenUIHarbour::Report(const FString& Message)
{
    bReported = true;
    UE_LOG(LogTemp, Display, TEXT("OPENUI_WORLD_ACTION ToAssistant frame=%d bytes=%d message=%s"), Frame, Position, *Message);
}

void AOpenUIHarbour::Telemetry(int32 Distance)
{
    const FString Json = Distance == 0 ?
        TEXT("{\"distance\":0,\"severity\":\"resolved\",\"title\":\"D4 secured\",\"body\":\"Mooring checked. Channel clear.\"}") :
        FString::Printf(TEXT("{\"distance\":%d,\"severity\":\"critical\",\"title\":\"Crosswind at D4\",\"body\":\"Drone 07 en route.\"}"), Distance);
    View->SetToolResult(TEXT("telemetry"), Json);
    UE_LOG(LogTemp, Display, TEXT("OPENUI_WORLD_ACTION tool_result frame=%d bytes=%d distance=%d alert=%s"),
        Frame, Position, Distance, *Spatial->Alert);
}

void AOpenUIHarbour::DrawRoute(double Travel)
{
    for (int32 I = 0; I < Route.Num(); ++I)
    {
        const double Start = double(I) / Route.Num();
        const double End = double(I+1) / Route.Num();
        if (Start >= Travel) break;
        auto* Trace = Route[I].Get();
        if (Trace->IsVisible() && End < Travel - .02) continue;
        FVector From = Harbour::RoutePoint(Landing, Start);
        FVector To = Harbour::RoutePoint(Landing, FMath::Min(Travel, End));
        From.Z = To.Z = 101;
        Trace->SetWorldLocationAndRotation((From + To) * .5, (To - From).Rotation());
        Trace->SetWorldScale3D(FVector((To - From).Size() + .2, 1.25, .45) / 100.);
        Trace->SetVisibility(true);
    }
}

void AOpenUIHarbour::Fly()
{
    using namespace Harbour;
    if (LaunchFrame < 0 || Remaining == 0 || !Drone) return;
    const double T = FMath::Clamp((Frame - LaunchFrame) / 221., 0., 1.);
    const double Travel = Ease((T - .09) / .82);
    const double Lift = Ease(T / .22) * Ease((1. - T) / .22);
    const FVector At = RoutePoint(Landing, Travel) + FVector(0,0,66*Lift);
    DrawRoute(Travel);
    Searchlight->SetIntensity(13.f * static_cast<float>(Lift * Lift));
    Drone->SetActorLocationAndRotation(At, FRotator(0, -10 * Travel, 9 * FMath::Sin(T * 2. * PI)));
    const int32 Distance = FMath::RoundToInt(360. * (Landing - At).Size() / (Landing - Base).Size());
    const int32 Next = T >= 1. ? 0 : FMath::Clamp(Distance, 1, Remaining);
    if (Next == Remaining) return;
    Remaining = Next;
    if (Remaining == 0)
        UE_LOG(LogTemp, Display, TEXT("OPENUI_WORLD_ACTION arrived frame=%d bytes=%d"), Frame, Position);
    Telemetry(Remaining);
    // The same button now holds the core's ToAssistant action.
    if (Remaining == 0 && Spatial->Alert == TEXT("resolved")) Press(EKeys::Gamepad_FaceButton_Bottom);
}

void AOpenUIHarbour::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!View || FScreenshotRequest::IsScreenshotRequested()) return;
    if (Frame >= FrameCount)
    {
        if (!FramesDir.IsEmpty()) FPlatformMisc::RequestExit(false);
        SetActorTickEnabled(false);
        return;
    }
    Spatial->StoryFrame = Frame;
    FeedRecording();
    if (Frame == 753) View->SlateView()->FocusNode(TEXT("dispatch"));
    if (Frame == 790) Harbour::Press(EKeys::Gamepad_FaceButton_Bottom);
    Fly();
    UpdateScene();
    Spatial->Advance(Harbour::Step);
    const FString Readout = bReported ? TEXT("SCRIPTED    /    D4 CLEAR    /    ToAssistant") :
        FString::Printf(TEXT("RECORDED   /   SCRIPTED INPUT      %d B"), Position);
    Status->SetText(FText::FromString(Readout));
    const TCHAR* Unit = LaunchFrame < 0 ? TEXT("idle") : Remaining ? TEXT("moving") : TEXT("arrived");
    for (int32 Mark : {15, 220, 295, 405, 575, 695, 764, 790, 901, 1011, 1110})
    {
        if (Frame == Mark)
            UE_LOG(LogTemp, Display, TEXT("OPENUI_WORLD frame=%d bytes=%d bindings=%d bars=%d beacons=%d alert=%s unit=%s"),
                Frame, Position, Spatial->BindingCount(), Spatial->BarCount(), Spatial->CountType(TEXT("Beacon")), *Spatial->Alert, Unit);
    }
    if (Frame >= 0 && !FramesDir.IsEmpty())
    {
        const FString File = FPaths::Combine(FramesDir, FString::Printf(TEXT("frame-%04d.png"), Frame));
        FScreenshotRequest::RequestScreenshot(File, true, false);
    }
    ++Frame;
}

void AOpenUIHarbour::EndPlay(const EEndPlayReason::Type Reason)
{
    if (Hud && GetWorld()->GetGameViewport()) GetWorld()->GetGameViewport()->RemoveViewportWidgetContent(Hud.ToSharedRef());
    if (Spatial) Spatial->AttachView(nullptr);
    Hud.Reset();
    Status.Reset();
    Super::EndPlay(Reason);
}
