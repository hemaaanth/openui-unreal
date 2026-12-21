#include "OpenUIRoomMode.h"
#include "OpenUIHarbour.h"
#include "OpenUIGlobe.h"
#include "OpenUIView.h"
#include "SOpenUIView.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Scene.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "Input/Events.h"
#include "InputCoreTypes.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Styling/CoreStyle.h"
#include "UnrealClient.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
const FVector ScreenCenter(400, 0, 192);
void PressKey(const FKey& Button)
{
    FSlateApplication& App = FSlateApplication::Get();
    const FKeyEvent Event(Button, FModifierKeysState(), 0u, false, 0, 0);
    App.ProcessKeyDownEvent(Event);
    App.ProcessKeyUpEvent(Event);
}
}

AOpenUIRoomMode::AOpenUIRoomMode()
{
    DefaultPawnClass = nullptr;
    HUDClass = nullptr;
}

void AOpenUIRoomMode::StartPlay()
{
    Super::StartPlay();
    if (FParse::Param(FCommandLine::Get(), TEXT("OpenUITests"))) return;
    if (FParse::Param(FCommandLine::Get(), TEXT("OpenUIGlobe"))) GetWorld()->SpawnActor<AOpenUIGlobe>();
    else if (FParse::Param(FCommandLine::Get(), TEXT("OpenUIWorld"))) GetWorld()->SpawnActor<AOpenUIHarbour>();
    else GetWorld()->SpawnActor<AOpenUIRoomStage>();
}

AOpenUIRoomStage::AOpenUIRoomStage()
{
    PrimaryActorTick.bCanEverTick = true;
}

void AOpenUIRoomStage::BeginPlay()
{
    Super::BeginPlay();
    bFlat = FParse::Param(FCommandLine::Get(), TEXT("OpenUIFlat"));
    FParse::Value(FCommandLine::Get(), TEXT("OpenUIFrames="), FramesDir);
    FParse::Value(FCommandLine::Get(), TEXT("OpenUIFrameCount="), FrameCount);
    View = NewObject<UOpenUIView>(this);
    View->OnToAssistant.AddDynamic(this, &AOpenUIRoomStage::OnMessage);
    Replay = UOpenUIBlueprintLibrary::PlayRecording(View, TEXT("Data/demo-library.json"), TEXT("Data/streams/hero.oui"), 3);
    if (!Replay || !GetWorld()->GetGameViewport())
    {
        UE_LOG(LogTemp, Error, TEXT("OPENUI_ROOM missing recording or viewport"));
        FPlatformMisc::RequestExit(false);
        return;
    }

    Screen = SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
    [
        SNew(SBox).WidthOverride(1920).HeightOverride(1080)
        [
            SNew(SVerticalBox)
            + SVerticalBox::Slot().AutoHeight()
            [
                SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")))
                .BorderBackgroundColor(FLinearColor(.013f, .06f, .095f)).Padding(FMargin(44, 15))
                [
                    SAssignNew(Caption, STextBlock).ColorAndOpacity(FLinearColor(.27f, .96f, .81f))
                    .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 18))
                ]
            ]
            + SVerticalBox::Slot().FillHeight(1)[View->TakeWidget()]
        ]
    ];
    if (bFlat) GetWorld()->GetGameViewport()->AddViewportWidgetContent(Screen.ToSharedRef(), 10);
    else BuildRoom();
    Camera = GetWorld()->SpawnActor<ACameraActor>();
    if (Camera)
    {
        UCameraComponent* Lens = Camera->GetCameraComponent();
        Lens->SetFieldOfView(60);
        Lens->SetConstraintAspectRatio(false);
        Lens->SetPostProcessBlendWeight(1.f);
        FPostProcessSettings& Exposure = Lens->PostProcessSettings;
        Exposure.bOverride_AutoExposureMethod = true;
        Exposure.AutoExposureMethod = AEM_Manual;
        // Disabling physical camera exposure fixes manual metering at EV100 zero.
        Exposure.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
        Exposure.AutoExposureApplyPhysicalCameraExposure = false;
        Exposure.bOverride_AutoExposureBias = true;
        Exposure.AutoExposureBias = 0.f;
        MoveCamera();
        if (auto* Controller = GetWorld()->GetFirstPlayerController()) Controller->SetViewTarget(Camera);
    }
    UE_LOG(LogTemp, Display, TEXT("OPENUI_ROOM recorded stream, scripted input, flat=%d"), bFlat);
}

void AOpenUIRoomStage::BuildRoom()
{
    UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
    UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    const FLinearColor Slate(.052f, .085f, .12f), Steel(.13f, .19f, .22f), Black(.012f, .018f, .023f);
    const FLinearColor Oak(.35f, .155f, .065f), Brass(.83f, .43f, .15f), Cream(.86f, .81f, .68f);
    const auto Shape = [&](FVector At, FVector Cm, FLinearColor Tint, UStaticMesh* Mesh = nullptr)
    {
        auto* Part = NewObject<UStaticMeshComponent>(this);
        Part->SetMobility(EComponentMobility::Movable);
        Part->SetStaticMesh(Mesh ? Mesh : Cube);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetWorldLocation(At);
        Part->SetWorldScale3D(Cm / 100.);
        if (auto* Material = Part->CreateDynamicMaterialInstance(0)) Material->SetVectorParameterValue(TEXT("Color"), Tint);
        Part->RegisterComponent();
    };

    // Harbor watch room. Dimensions are in centimetres. The lens looks along +X.
    Shape({0,0,-6}, {1000,1000,12}, Slate);
    Shape({0,0,410}, {1000,1000,20}, Steel);
    Shape({422,0,200}, {20,1000,400}, Slate);
    Shape({-490,0,200}, {20,1000,400}, Slate);
    for (int32 I = -5; I <= 5; ++I)
    {
        Shape({I*80.,0,.15}, {1,1000,.3}, Black);
        Shape({0,I*80.,.15}, {1000,1,.3}, Black);
        Shape({I*80.,0,396}, {6,1000,8}, Black);
    }
    for (int32 Side : {-1, 1})
    {
        Shape({0,Side*475.,200}, {1000,20,400}, Slate);
        Shape({0,Side*459.,110}, {1000,9,5}, Brass);
        Shape({402,Side*250.,192}, {14,5,302}, Brass);
        for (int32 I = 0; I < 16; ++I)
            Shape({403,Side*(266.+I*12),200}, {14,7,398}, I % 2 ? Oak : Oak * .73f);

        // Desk, legs, instrument case and rotary controls.
        Shape({278,Side*344.,84}, {112,166,8}, Oak);
        for (int32 Leg : {-1, 1}) Shape({278,Side*344.+Leg*72,40}, {88,8,80}, Black);
        Shape({282,Side*345.,107}, {53,96,38}, Steel);
        Shape({254,Side*345.,107}, {4,90,30}, Black);
        for (int32 Knob = 0; Knob < 5; ++Knob)
            Shape({270,Side*345.-32+Knob*16,130}, {8,8,9}, Knob ? Cream : Brass, Cylinder);
        // Pendant lamps hang over the side consoles.
        Shape({241,Side*343.,355}, {2,2,90}, Black, Cylinder);
        Shape({241,Side*343.,306}, {39,39,19}, Brass, Cylinder);
        Shape({241,Side*343.,294}, {31,31,6}, Cream, Cylinder);
        auto* Lamp = NewObject<UPointLightComponent>(this);
        Lamp->SetMobility(EComponentMobility::Movable);
        Lamp->SetWorldLocation({241,Side*343.,271});
        Lamp->SetIntensityUnits(ELightUnits::Candelas);
        Lamp->SetIntensity(28);
        Lamp->SetAttenuationRadius(490);
        Lamp->SetSourceRadius(12);
        Lamp->SetLightColor(FLinearColor(1.f, .52f, .21f));
        Lamp->RegisterComponent();
    }
    Shape({407,0,192}, {12,498,288}, Black);
    Shape({400,0,48}, {7,496,2}, Brass);
    Shape({364,0,27}, {60,502,7}, Oak);
    Shape({381,0,13}, {37,485,26}, Black);
    for (int32 I = -2; I <= 2; ++I)
        Shape({361,I*95.,13}, {4,1,26}, Brass);

    auto* Wash = NewObject<URectLightComponent>(this);
    Wash->SetMobility(EComponentMobility::Movable);
    Wash->SetWorldLocation({392,0,192});
    Wash->SetWorldRotation(FRotator(0,180,0));
    Wash->SetIntensityUnits(ELightUnits::Candelas);
    Wash->SetIntensity(55);
    Wash->SetLightColor(FLinearColor(.30f, .78f, 1.f));
    Wash->SetSourceWidth(444);
    Wash->SetSourceHeight(242);
    Wash->SetAttenuationRadius(940);
    Wash->SetCastShadows(false);
    Wash->RegisterComponent();

    auto* Wall = NewObject<UWidgetComponent>(this);
    Wall->SetWidgetSpace(EWidgetSpace::World);
    Wall->SetDrawSize(FVector2D(1920,1080));
    Wall->SetWindowFocusable(true);
    Wall->SetBlendMode(EWidgetBlendMode::Opaque);
    Wall->SetTickWhenOffscreen(true);
    Wall->SetCastShadow(false);
    Wall->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Wall->SetWorldLocation(ScreenCenter);
    Wall->SetWorldRotation(FRotator(0,180,0));
    Wall->SetWorldScale3D(FVector(.25));
    Wall->RegisterComponent();
    Wall->SetSlateWidget(Screen);
}

void AOpenUIRoomStage::MoveCamera()
{
    const double T = FMath::Clamp(Frame / 960., 0., 1.);
    const double Ease = 1. - (1.-T) * (1.-T) * (1.-T);
    const FVector Eye = FMath::Lerp(FVector(-376,-155,149), FVector(-62,-8,190), Ease);
    Camera->SetActorLocationAndRotation(Eye, (ScreenCenter - Eye).Rotation());
}

void AOpenUIRoomStage::OnMessage(const FString& Message)
{
    Assistant = Message;
    UE_LOG(LogTemp, Display, TEXT("OPENUI_ACTION ToAssistant %s"), *Message);
}

void AOpenUIRoomStage::ScriptedInput()
{
    const auto Native = View->SlateView();
    auto& App = FSlateApplication::Get();
    // All offsets are ticks from the start of the recording timeline.
    if (Frame == 427) App.SetKeyboardFocus(Native);
    if ((Frame >= 436 && Frame < 476 && Frame % 2 == 0) ||
        (Frame >= 588 && Frame < 620 && Frame % 2 == 0) ||
        (Frame >= 810 && Frame < 880 && Frame % 3 == 0))
    {
        PressKey(EKeys::Gamepad_RightShoulder);
    }
    if (Frame == 665) PressKey(EKeys::Gamepad_DPad_Down);
    constexpr TCHAR Contact[] = TEXT("Ari Park");
    const int32 SinceTyping = Frame - 674;
    if (SinceTyping >= 0 && SinceTyping % 4 == 0 && SinceTyping / 4 < 8 &&
        Native->FocusedKey() == TEXT("operator"))
    {
        App.ProcessKeyCharEvent(FCharacterEvent(Contact[SinceTyping / 4], FModifierKeysState(), 0u, false));
    }
    if (Frame == 716 || Frame == 746) PressKey(EKeys::Gamepad_DPad_Down);
    if (Frame == 729 || Frame == 777) PressKey(EKeys::Gamepad_FaceButton_Bottom);
    if (Frame == 665 || Frame == 716 || Frame == 746 || Frame == 777 || Frame == 880)
    {
        UE_LOG(LogTemp, Display, TEXT("OPENUI_SCRIPT frame=%d focus=%s offset=%.1f bytes=%d"),
            Frame, *Native->FocusedKey(), Native->ScrollOffset(), Replay->Position);
    }
}

void AOpenUIRoomStage::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!Replay || FScreenshotRequest::IsScreenshotRequested()) return;
    if (Frame >= FrameCount)
    {
        if (!FramesDir.IsEmpty()) FPlatformMisc::RequestExit(false);
        SetActorTickEnabled(false);
        return;
    }
    if (Camera) MoveCamera();
    if (Frame >= 45 && Replay->Position < Replay->TotalBytes) Replay->Advance();
    ScriptedInput();
    const FString Focus = View->SlateView()->FocusedKey();
    const FString Status = FString::Printf(TEXT("OpenUI    /    recorded stream    %d / %d bytes       ·       scripted input    /    %s"),
        Replay->Position, Replay->TotalBytes, Focus.IsEmpty() ? TEXT("screen") : *Focus);
    Caption->SetText(FText::FromString(Assistant.IsEmpty() ? Status : Status + TEXT("       ·       ToAssistant    ") + Assistant));
    if (Frame >= 0 && !FramesDir.IsEmpty())
    {
        const FString File = FPaths::Combine(FramesDir, FString::Printf(TEXT("frame-%04d.png"), Frame));
        // Flat mode includes the Slate overlay. The wall is part of the scene.
        FScreenshotRequest::RequestScreenshot(File, bFlat, false);
    }
    ++Frame;
}

void AOpenUIRoomStage::EndPlay(const EEndPlayReason::Type Reason)
{
    if (bFlat && Screen && GetWorld()->GetGameViewport())
        GetWorld()->GetGameViewport()->RemoveViewportWidgetContent(Screen.ToSharedRef());
    Screen.Reset();
    Caption.Reset();
    Super::EndPlay(Reason);
}
