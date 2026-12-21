#include "OpenUIGlobe.h"
#include "OpenUIGlobeBindings.h"
#include "OpenUIView.h"
#include "SOpenUIView.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Scene.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Styling/CoreStyle.h"
#include "UnrealClient.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace GlobeScene
{
    // Slate shows counts from the same children that the globe places in 3D.
    class SNetworkSummary final : public SOpenUIComponent
    {
    public:
        SLATE_BEGIN_ARGS(SNetworkSummary) {}
        SLATE_END_ARGS()
        void Construct(const FArguments&, const FString& Type)
        {
            if (Type == TEXT("Globe"))
            {
                ChildSlot
                [
                    SAssignNew(Caption, STextBlock).Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 18))
                    .ColorAndOpacity(FLinearColor(.31f,.94f,.93f))
                ];
            }
        }

        void Apply(const TArray<TSharedPtr<SOpenUIComponent>>& Items, const TOptional<FString>&) override
        {
            if (!Caption) return;
            int32 Pins = 0, Routes = 0;
            for (const auto& Item : Items)
            {
                if (Item->ComponentType == TEXT("GeoPin")) ++Pins;
                bool bShown = false;
                if (Item->ComponentType == TEXT("RouteArc") && Item->Props &&
                    Item->Props->TryGetBoolField(TEXT("visible"), bShown) && bShown) ++Routes;
            }
            Caption->SetText(FText::FromString(FString::Printf(TEXT("%02d STATIONS     /     %02d LINKS"), Pins, Routes)));
        }
    private:
        TSharedPtr<STextBlock> Caption;
    };

    void Register(UOpenUIWorldRenderer* Spatial, UOpenUIView* View)
    {
        Spatial->RegisterBinding(TEXT("Globe"), UOpenUIGlobeBinding::StaticClass());
        Spatial->RegisterBinding(TEXT("GeoPin"), UOpenUIGeoPinBinding::StaticClass());
        Spatial->RegisterBinding(TEXT("RouteArc"), UOpenUIRouteArcBinding::StaticClass());
        for (const TCHAR* Kind : {TEXT("Globe"), TEXT("GeoPin"), TEXT("RouteArc")})
            View->SlateView()->RegisterComponent(Kind, [](const FString& Type) -> TSharedRef<SOpenUIComponent>
            {
                return SNew(SNetworkSummary, Type);
            });
        Spatial->AttachView(View);
    }
}

AOpenUIGlobe::AOpenUIGlobe()
{
    PrimaryActorTick.bCanEverTick = true;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Observatory")));
    Spatial = CreateDefaultSubobject<UOpenUIWorldRenderer>(TEXT("WorldRenderer"));
}

void AOpenUIGlobe::BeginPlay()
{
    Super::BeginPlay();
    FParse::Value(FCommandLine::Get(), TEXT("OpenUIFrames="), FramesDir);
    FParse::Value(FCommandLine::Get(), TEXT("OpenUIFrameCount="), FrameCount);
    const FString Data = FPaths::Combine(FPaths::ProjectContentDir(), TEXT("World"));
    FString Library;
    if (!GetWorld()->GetGameViewport() ||
        !FFileHelper::LoadFileToString(Library, *FPaths::Combine(Data, TEXT("globe-library.json"))) ||
        !FFileHelper::LoadFileToArray(Recording, *FPaths::Combine(Data, TEXT("globe.oui"))) || Recording.IsEmpty())
    {
        UE_LOG(LogTemp, Error, TEXT("OPENUI_WORLD missing globe recording, library or viewport"));
        FPlatformMisc::RequestExit(false);
        return;
    }
    View = NewObject<UOpenUIView>(this);
    View->SetLibraryJson(Library);
    Spatial->SetComponentTickEnabled(false);
    GlobeScene::Register(Spatial, View);
    GlobeScene::BuildSky(this, Spatial);

    Hud = SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
    [
        SNew(SBox).WidthOverride(1920).HeightOverride(1080)
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1).Padding(42,46,0,46)
            [
                SNew(SVerticalBox)
                + SVerticalBox::Slot().AutoHeight()
                [
                    SNew(STextBlock).Text(FText::FromString(TEXT("ROUTE ATLAS")))
                    .ColorAndOpacity(FLinearColor(.72f,.86f,1.f)).Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 19))
                ]
                + SVerticalBox::Slot().FillHeight(1)[SNew(SBox)]
                + SVerticalBox::Slot().AutoHeight()
                [
                    SNew(STextBlock).Text(FText::FromString(TEXT("BACKBONE")))
                    .ColorAndOpacity(FLinearColor(1.f,.64f,.21f)).Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 15))
                ]
                + SVerticalBox::Slot().AutoHeight().Padding(0,6,0,0)
                [
                    SNew(STextBlock).Text(FText::FromString(TEXT("RELAY")))
                    .ColorAndOpacity(FLinearColor(.15f,.89f,1.f)).Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 15))
                ]
            ]
            + SHorizontalBox::Slot().AutoWidth().Padding(0,42,42,42)
            [
                SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
                [
                    SNew(SBox).WidthOverride(570).HeightOverride(1120)
                    [
                        SNew(SVerticalBox)
                        + SVerticalBox::Slot().AutoHeight()
                        [
                            SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")))
                            .BorderBackgroundColor(FLinearColor(.015f,.075f,.11f)).Padding(FMargin(32, 18))
                            [
                                SAssignNew(Status, STextBlock).Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 16))
                                .ColorAndOpacity(FLinearColor(.31f,.94f,.93f))
                            ]
                        ]
                        + SVerticalBox::Slot().FillHeight(1)[View->TakeWidget()]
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
        Lens->SetFieldOfView(52);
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
        Post.BloomIntensity = .72f;
        Post.bOverride_BloomThreshold = true;
        Post.BloomThreshold = .74f;
        MoveLens();
        if (auto* PC = GetWorld()->GetFirstPlayerController()) PC->SetViewTarget(Camera);
    }
}

void AOpenUIGlobe::MoveLens()
{
    if (!Camera) return;
    const double T = FMath::Clamp(Frame / 780., 0., 1.);
    const double Orbit = .13 * FMath::Cos(5. * T);
    const double Height = .17 + .073 * FMath::Sin(6. * T);
    const double Distance = 764. - 51. * FMath::Sin(UE_DOUBLE_PI * T) + 78. * FMath::Square(FMath::Max(0., 1. - Frame / 160.));
    const FVector Eye = FVector(-FMath::Cos(Height) * FMath::Cos(Orbit),
                                 FMath::Cos(Height) * FMath::Sin(Orbit), FMath::Sin(Height)) * Distance;
    const FVector Aim = FVector(FMath::Sin(Orbit), FMath::Cos(Orbit), 0) * (Distance * .141);
    Camera->SetActorLocationAndRotation(Eye, (Aim - Eye).Rotation());
}

void AOpenUIGlobe::Feed()
{
    if (Frame < 0 || Position == Recording.Num()) return;
    struct FCue { int32 At; int32 Bytes; };
    const FCue Cues[] = {{0,248}, {20,325}, {116,653}, {227,1160}, {271,1325}, {328,1650}, {738,Recording.Num()}};
    int32 Until = Recording.Num();
    for (int32 I = 1; I < static_cast<int32>(UE_ARRAY_COUNT(Cues)); ++I)
    {
        const auto& A = Cues[I-1];
        const auto& B = Cues[I];
        if (Frame > B.At) continue;
        Until = A.Bytes + (B.Bytes - A.Bytes) * (Frame - A.At) / (B.At - A.At);
        break;
    }
    Until = FMath::Min(Until, Recording.Num());
    if (Until <= Position) return;
    View->PushBytes(MakeArrayView(Recording.GetData() + Position, Until - Position));
    Position = Until;
    if (Position == Recording.Num()) View->EndStream();
}

void AOpenUIGlobe::ScriptedInput()
{
    const auto Native = View->SlateView();
    if (Frame == 331) Native->FocusNode(TEXT("filter"));
    if (Frame == 453) Native->FocusNode(TEXT("bearing"));
    auto Edit = [&](const TCHAR* Key, const TCHAR* Variable, const FString& Value)
    {
        const bool bApplied = Native->SetControlValue(Key, Value);
        UE_LOG(LogTemp, Display, TEXT("OPENUI_SCRIPT frame=%d focus=%s state=%s value=%s applied=%d bytes=%d"),
            Frame, *Native->FocusedKey(), Variable, *Value, int32(bApplied), Position);
    };
    if (Frame == 365 || Frame == 430)
        Edit(TEXT("filter"), TEXT("$routes"), Frame == 365 ? TEXT("false") : TEXT("true"));
    if (Frame >= 470 && Frame <= 575 && (Frame - 470) % 3 == 0)
        Edit(TEXT("bearing"), TEXT("$lon"), FString::FromInt(-21 + Frame - 470));
    if (Frame >= 610 && Frame <= 700 && (Frame - 610) % 3 == 0)
        Edit(TEXT("bearing"), TEXT("$lon"), FString::FromInt(81 - (Frame - 610)));
}

void AOpenUIGlobe::LogState() const
{
    int32 Shown = 0;
    const auto Earth = Spatial->GetNode(TEXT("earth"));
    for (const auto& Key : Earth.ChildKeys)
    {
        const auto* Arc = Cast<UOpenUIRouteArcBinding>(Spatial->FindBinding(Key));
        if (Arc && Arc->ActorAt(0) && !Arc->ActorAt(0)->IsHidden()) ++Shown;
    }
    const auto* Planet = Spatial->FindBinding(TEXT("earth"));
    const auto* Body = Planet ? Planet->ActorAt(0) : nullptr;
    UE_LOG(LogTemp, Display, TEXT("OPENUI_WORLD frame=%d bytes=%d bindings=%d pins=%d arcs=%d visible=%d target=%.0f yaw=%.1f"),
        Frame, Position, Spatial->BindingCount(), Spatial->CountType(TEXT("GeoPin")), Spatial->CountType(TEXT("RouteArc")),
        Shown, Planet ? Planet->TargetAt(0) : 0., Body ? Body->GetActorRotation().Yaw : 0.);
}

void AOpenUIGlobe::Tick(float DeltaSeconds)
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
    Feed();
    ScriptedInput();
    MoveLens();
    Spatial->Advance(1.f / 30.f);
    Status->SetText(FText::FromString(FString::Printf(TEXT("RECORDED    /    SCRIPTED INPUT      %d B"), Position)));
    for (int32 Mark : {0, 115, 227, 330, 365, 410, 430, 530, 590, 700, 760})
        if (Frame == Mark) LogState();
    if (Frame >= 0 && !FramesDir.IsEmpty())
    {
        const FString File = FPaths::Combine(FramesDir, FString::Printf(TEXT("frame-%04d.png"), Frame));
        FScreenshotRequest::RequestScreenshot(File, true, false);
    }
    ++Frame;
}

void AOpenUIGlobe::EndPlay(const EEndPlayReason::Type Reason)
{
    if (Hud && GetWorld()->GetGameViewport()) GetWorld()->GetGameViewport()->RemoveViewportWidgetContent(Hud.ToSharedRef());
    if (Spatial) Spatial->AttachView(nullptr);
    Hud.Reset();
    Status.Reset();
    Super::EndPlay(Reason);
}
