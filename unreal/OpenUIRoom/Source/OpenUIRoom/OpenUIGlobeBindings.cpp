#include "OpenUIGlobeBindings.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/WidgetComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Math/RandomStream.h"
#include "Misc/App.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Text/STextBlock.h"

namespace GlobeScene
{
    constexpr double Radius = 142.;
    constexpr double Tau = 2. * UE_DOUBLE_PI;
    constexpr int32 Steps = 32;
    const FLinearColor Gold(3.f, 1.02f, .095f);
    const FLinearColor Ice(.025f, 1.45f, 2.25f);

    FVector Normal(double Lat, double Lon)
    {
        const double A = FMath::DegreesToRadians(FMath::Clamp(Lat, -90., 90.));
        const double B = FMath::DegreesToRadians(Lon);
        return {-FMath::Cos(A) * FMath::Cos(B), FMath::Cos(A) * FMath::Sin(B), FMath::Sin(A)};
    }

    FTransform Segment(FVector Start, FVector End, double Width)
    {
        const FVector Delta = End - Start;
        return FTransform(Delta.Rotation(), (Start + End) * .5,
            FVector(Delta.Size() + Width * .4, Width, Width) / 100.);
    }

    UStaticMeshComponent* Prepare(AActor* Owner, USceneComponent* Parent, UStaticMesh* Mesh)
    {
        auto* Part = NewObject<UStaticMeshComponent>(Owner);
        Part->SetupAttachment(Parent);
        Part->SetMobility(EComponentMobility::Movable);
        Part->SetStaticMesh(Mesh);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetCastShadow(false);
        return Part;
    }

    UStaticMeshComponent* Shape(AActor* Owner, double Diameter = 0.)
    {
        auto* Mesh = LoadObject<UStaticMesh>(nullptr, Diameter > 0. ?
            TEXT("/Engine/BasicShapes/Sphere.Sphere") : TEXT("/Engine/BasicShapes/Cube.Cube"));
        auto* Part = Prepare(Owner, Owner->GetRootComponent(), Mesh);
        if (Diameter > 0.) Part->SetRelativeScale3D(FVector(Diameter / 100.));
        Part->RegisterComponent();
        return Part;
    }

    // Share one material per group. The widget material works on ordinary meshes in game mode.
    USceneComponent* Batch(AActor* Owner, UOpenUIWorldRenderer* Spatial, const TArray<FTransform>& Poses,
                           FLinearColor Tint, UStaticMeshComponent* Source = nullptr)
    {
        auto* Parent = NewObject<USceneComponent>(Owner);
        Parent->SetupAttachment(Owner->GetRootComponent());
        Parent->SetMobility(EComponentMobility::Movable);
        Parent->RegisterComponent();
        auto* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
        if (Source) Spatial->Illuminate(Source, Tint);
        for (const auto& Pose : Poses)
        {
            auto* Part = Prepare(Owner, Parent, Cube);
            Part->SetRelativeTransform(Pose);
            if (Source) Part->SetMaterial(0, Source->GetMaterial(0));
            else
            {
                Spatial->Illuminate(Part, Tint);
                Source = Part;
            }
            Part->RegisterComponent();
        }
        return Parent;
    }

    // Hand-drawn silhouettes in longitude and latitude. These are decorative.
    bool Land(double X, double Y)
    {
        static const TArray<TArray<FVector2D>> Shapes = {
            {{-168,66},{-154,71},{-126,70},{-100,74},{-80,72},{-92,56},{-79,51},{-75,62},
             {-55,52},{-68,45},{-81,32},{-80,25},{-87,30},{-97,27},{-94,18},{-86,21},
             {-83,11},{-77,8},{-82,8},{-105,20},{-117,33},{-125,49},{-133,56},{-149,61},{-165,55}},
            {{-73,12},{-60,9},{-51,1},{-35,-6},{-41,-22},{-53,-33},{-65,-43},{-67,-55},
             {-75,-51},{-72,-19},{-81,-5},{-78,7}},
            {{-73,78},{-48,84},{-15,80},{-22,69},{-44,59},{-53,66}},
            {{-17,15},{-9,30},{0,36},{11,37},{12,32},{32,31},{43,12},{51,12},{40,-5},
             {40,-15},{32,-26},{28,-34},{18,-35},{12,-18},{9,3},{-6,5},{-16,10}},
            {{44,-16},{50,-12},{47,-25},{43,-23}},
            {{-10,36},{-9,43},{-1,44},{-5,49},{9,55},{23,54},{29,60},{20,66},{9,56},
             {5,60},{18,70},{33,70},{43,65},{65,70},{80,73},{106,77},{121,71},{154,72},
             {179,66},{160,58},{146,58},{135,44},{121,39},{121,23},{109,19},{106,10},
             {100,14},{104,2},{97,7},{92,22},{88,22},{78,8},{69,23},{57,27},{49,30},
             {56,21},{44,13},{35,29},{28,39},{18,40},{14,37},{9,44},{4,43},{-3,37}},
            {{-6,50},{-8,58},{0,55},{1,51}},{{-25,64},{-20,67},{-13,65},{-17,63}},
            {{113,-22},{121,-16},{132,-12},{139,-17},{143,-10},{154,-26},{147,-38},{129,-31},{115,-35}},
            {{95,5},{105,-4},{113,-7},{130,-9},{115,-10},{102,-7}},
            {{109,1},{117,7},{119,-3},{111,-4}},{{130,32},{142,44},{141,36}}
        };
        for (const auto& Outline : Shapes)
        {
            bool bInside = false;
            FVector2D Last = Outline.Last();
            for (const FVector2D& Point : Outline)
            {
                if ((Point.Y > Y) != (Last.Y > Y) &&
                    X < (Last.X - Point.X) * (Y - Point.Y) / (Last.Y - Point.Y) + Point.X)
                    bInside = !bInside;
                Last = Point;
            }
            if (bInside) return true;
        }
        return false;
    }

    void Atlas(AActor* Planet, UOpenUIWorldRenderer* Spatial)
    {
        auto* Ocean = Shape(Planet, Radius * 2.);
        auto* Surface = LoadObject<UMaterialInterface>(nullptr,
            TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
        if (auto* Mat = Ocean->CreateDynamicMaterialInstance(0, Surface))
            Mat->SetVectorParameterValue(TEXT("Color"), FLinearColor(.009f,.038f,.106f));

        TArray<FTransform> Grid, Equator, Tiles;
        for (int32 I = 0; I < 72; ++I)
        {
            const double A = I * 5.;
            for (int32 Y = -75; Y <= 75; Y += 15)
                (Y ? Grid : Equator).Add(Segment(Normal(Y, A) * (Radius + .44),
                    Normal(Y, A + 5.) * (Radius + .44), Y ? .38 : .58));
            if (I >= 36) continue;
            for (int32 X = 0; X < 360; X += 15)
                Grid.Add(Segment(Normal(A - 90., X) * (Radius + .44),
                    Normal(A - 85., X) * (Radius + .44), .38));
        }
        for (int32 Lat = -55; Lat < 84; Lat += 2)
        {
            const double Stride = 2. / FMath::Cos(FMath::DegreesToRadians(double(Lat)));
            for (double Lon = -179.; Lon < 180.; Lon += Stride)
            {
                if (!Land(Lon, Lat)) continue;
                const FVector N = Normal(Lat, Lon);
                Tiles.Emplace(N.Rotation(), N * (Radius + .65), FVector(.009,.029,.029));
            }
        }
        Batch(Planet, Spatial, Grid, {.018f,.19f,.32f});
        Batch(Planet, Spatial, Equator, {.02f,.46f,.70f});
        Batch(Planet, Spatial, Tiles, {.055f,.39f,.54f});
    }

    void BuildSky(AActor* Stage, UOpenUIWorldRenderer* Spatial)
    {
        FRandomStream Random(407);
        TArray<FTransform> Stars, Dial;
        for (int32 I = 0; I < 950; ++I)
        {
            const FVector At(Random.FRandRange(350.f,1300.f), Random.FRandRange(-1200.f,1200.f),
                             Random.FRandRange(-920.f,580.f));
            Stars.Emplace(FRotator::ZeroRotator, At, FVector(Random.FRandRange(.005f,.017f)));
        }
        Batch(Stage, Spatial, Stars, {.34f,.56f,.8f});
        // The stationary dial shows how the geographic grid moves under it.
        const FVector Up(.18,0,.984);
        for (int32 I = 0; I < 240; ++I)
        {
            const double A = Tau * I / 240.;
            const FVector V = FVector::RightVector * FMath::Cos(A) + Up * FMath::Sin(A);
            Dial.Add(Segment(V * 172., V * (I % 10 ? 174. : 178.), I % 10 ? .44 : .78));
        }
        Batch(Stage, Spatial, Dial, {.085f,.28f,.42f});
        auto Light = [&](FVector At, FLinearColor Tint, float Intensity)
        {
            auto* Source = NewObject<UPointLightComponent>(Stage);
            Source->SetMobility(EComponentMobility::Movable);
            Source->SetWorldLocation(At);
            Source->SetIntensityUnits(ELightUnits::Candelas);
            Source->SetIntensity(Intensity);
            Source->SetLightColor(Tint);
            Source->SetAttenuationRadius(810);
            Source->SetSourceRadius(58);
            Source->SetCastShadows(false);
            Source->RegisterComponent();
        };
        Light({-325,-210,320}, {.38f,.74f,1.f}, 105.f);
        Light({85,230,52}, {.08f,.7f,1.f}, 92.f);
        Light({-80,-240,-120}, {.2f,.4f,1.f}, 26.f);
    }
}

void UOpenUIGlobePart::Bind_Implementation(const FOpenUIWorldNode& Node)
{
    AActor* Part = GetWorld() ? GetWorld()->SpawnActor<AActor>() : nullptr;
    if (!Part) return;
    Body = Part;
    auto* Origin = NewObject<USceneComponent>(Part);
    Origin->SetMobility(EComponentMobility::Movable);
    Part->SetRootComponent(Origin);
    Origin->RegisterComponent();
}

void UOpenUIGlobePart::Unbind_Implementation()
{
    if (Body.IsValid()) Body->Destroy();
    Body.Reset();
}

AActor* UOpenUIGlobePart::ActorAt(int32 Index) const
{
    return Index == 0 ? Body.Get() : nullptr;
}

void UOpenUIGlobeBinding::Bind_Implementation(const FOpenUIWorldNode& Node)
{
    Super::Bind_Implementation(Node);
    if (!Body.IsValid()) return;
    Degrees = UOpenUIWorldProperties::ReadNumber(Node, TEXT("rotation"));
    if (FApp::CanEverRender()) GlobeScene::Atlas(Body.Get(), Renderer);
}

void UOpenUIGlobeBinding::Update_Implementation(const FOpenUIWorldNode& Node)
{
    if (!Body.IsValid()) return;
    Longitude = UOpenUIWorldProperties::ReadNumber(Node, TEXT("rotation"));
    for (const FString& Key : Node.ChildKeys)
    {
        auto* Feature = Cast<UOpenUIGlobePart>(Renderer->FindBinding(Key));
        if (!Feature || Feature == this) continue;
        auto* Child = Feature->ActorAt(0);
        if (Child && Child->GetAttachParentActor() != Body.Get())
            Child->AttachToActor(Body.Get(), FAttachmentTransformRules::KeepRelativeTransform);
    }
    Step(0);
}

void UOpenUIGlobeBinding::Step(float Seconds)
{
    Degrees += (Longitude - Degrees) * FMath::Clamp(Seconds * 10., 0., 1.);
    if (Body.IsValid()) Body->SetActorRotation(FRotator(0, Degrees, 0));
}

void UOpenUIGeoPinBinding::Bind_Implementation(const FOpenUIWorldNode& Node)
{
    Super::Bind_Implementation(Node);
    if (!Body.IsValid() || !FApp::CanEverRender()) return;
    auto* Owner = Body.Get();
    Dot = GlobeScene::Shape(Owner, 4.6);
    Dot->SetRelativeLocation(FVector(2.4,0,0));
    TArray<FTransform> Ring;
    auto Point = [](int32 I)
    {
        const double A = GlobeScene::Tau * I / 32.;
        return FVector(1.4, FMath::Cos(A) * 6., FMath::Sin(A) * 6.);
    };
    for (int32 I = 0; I < 32; ++I)
        Ring.Add(GlobeScene::Segment(Point(I), Point(I + 1), .6));
    Ripple = GlobeScene::Batch(Owner, Renderer, Ring, GlobeScene::Gold, Dot.Get());

    auto* Light = NewObject<UPointLightComponent>(Owner);
    Light->SetupAttachment(Owner->GetRootComponent());
    Light->SetMobility(EComponentMobility::Movable);
    Light->SetRelativeLocation(FVector(10,0,0));
    Light->SetIntensityUnits(ELightUnits::Candelas);
    Light->SetCastShadows(false);
    Light->SetAttenuationRadius(37);
    Light->SetSourceRadius(5);
    Light->RegisterComponent();
    Lamp = Light;

    auto* Sign = NewObject<UWidgetComponent>(Owner);
    Plate = Sign;
    Sign->SetWidgetSpace(EWidgetSpace::World);
    Sign->SetBlendMode(EWidgetBlendMode::Opaque);
    Sign->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Sign->SetWindowFocusable(false);
    Sign->SetCastShadow(false);
    Sign->RegisterComponent();
    Sign->SetSlateWidget(
        SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")))
        .BorderBackgroundColor(FLinearColor(.004f,.016f,.035f)).Padding(0)
        .HAlign(HAlign_Center).VAlign(VAlign_Center)
        [ SAssignNew(Label, STextBlock).Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 26)) ]);
}

void UOpenUIGeoPinBinding::Update_Implementation(const FOpenUIWorldNode& Node)
{
    if (!Body.IsValid()) return;
    const FVector N = GlobeScene::Normal(UOpenUIWorldProperties::ReadNumber(Node, TEXT("lat")),
                                        UOpenUIWorldProperties::ReadNumber(Node, TEXT("lon")));
    Body->SetActorRelativeLocation(N * GlobeScene::Radius);
    Body->SetActorRelativeRotation(N.Rotation());
    if (!Label || !Plate.IsValid()) return;
    const bool bHub = UOpenUIWorldProperties::ReadString(Node, TEXT("status")) == TEXT("hub");
    const FString Name = UOpenUIWorldProperties::ReadString(Node, TEXT("label")).Left(20);
    const FLinearColor Tint = bHub ? GlobeScene::Gold : GlobeScene::Ice;
    Label->SetText(FText::FromString(Name));
    Label->SetColorAndOpacity(FSlateColor(bHub ? FLinearColor(1.f,.76f,.32f) : FLinearColor(.54f,.89f,1.f)));
    Plate->SetDrawSize(FVector2D(44 + 26 * Name.Len(), 54));
    Renderer->Illuminate(Dot.Get(), Tint);
    if (Lamp.IsValid()) Lamp->SetLightColor(Tint);
}

void UOpenUIGeoPinBinding::Step(float Seconds)
{
    if (!Body.IsValid() || !Plate.IsValid()) return;
    Age += Seconds;
    const double Pulse = .5 + .5 * FMath::Sin(Age * 4.);
    if (Ripple.IsValid()) Ripple->SetRelativeScale3D(FVector(1., .86 + Pulse * .65, .86 + Pulse * .65));
    if (Lamp.IsValid()) Lamp->SetIntensity(static_cast<float>(.42 + Pulse * .72));
    auto* PC = GetWorld()->GetFirstPlayerController();
    if (!PC) return;
    FVector Eye;
    FRotator Look;
    PC->GetPlayerViewPoint(Eye, Look);
    const FVector Position = Body->GetActorLocation();
    const FVector Sight = Position - Eye;
    const double Facing = FVector::DotProduct(Body->GetActorForwardVector(), -Sight.GetSafeNormal());
    Plate->SetVisibility(Facing > .055);
    if (Facing <= .055) return;
    // Keep type at a constant angular size and move it in front of the routes.
    const FVector Up = Look.RotateVector(FVector::UpVector);
    const double Depth = FVector::DotProduct(Sight, Look.Vector());
    const double Scale = FMath::Clamp(Depth / 700., .55, 1.4);
    const FVector At = Eye + (Sight + Up * (16. * Scale)) * .68;
    Plate->SetWorldScale3D(FVector(.18 * .68 * Scale));
    Plate->SetWorldLocationAndRotation(At, (-Look.Vector()).Rotation());
}

void UOpenUIRouteArcBinding::Update_Implementation(const FOpenUIWorldNode& Node)
{
    using namespace GlobeScene;
    if (!Body.IsValid()) return;
    const FVector Start = Normal(UOpenUIWorldProperties::ReadNumber(Node, TEXT("fromLat")),
                                 UOpenUIWorldProperties::ReadNumber(Node, TEXT("fromLon")));
    const FVector End = Normal(UOpenUIWorldProperties::ReadNumber(Node, TEXT("toLat")),
                               UOpenUIWorldProperties::ReadNumber(Node, TEXT("toLon")));
    const bool bTrunk = UOpenUIWorldProperties::ReadString(Node, TEXT("kind")) == TEXT("trunk");
    bool bEnabled = false;
    if (Node.Props) Node.Props->TryGetBoolField(TEXT("visible"), bEnabled);
    if (bEnabled && !bVisible) Travel = 0.;
    bVisible = bEnabled;
    Body->SetActorHiddenInGame(!bVisible);
    const double DotProduct = FMath::Clamp(FVector::DotProduct(Start, End), -1., 1.);
    const double Angle = FMath::Acos(DotProduct);
    FVector Tangent = (End - Start * DotProduct).GetSafeNormal();
    if (Tangent.IsNearlyZero())
    {
        FVector Other;
        Start.FindBestAxisVectors(Tangent, Other);
    }
    // Sample the shorter great circle. Only the radial offset changes its altitude.
    Track.Reset();
    for (int32 I = 0; I <= Steps; ++I)
    {
        const double T = double(I) / Steps;
        const FVector Direction = Start * FMath::Cos(T * Angle) + Tangent * FMath::Sin(T * Angle);
        const double Lift = (bTrunk ? 37. : 25.) * FMath::Sin(T * UE_DOUBLE_PI);
        Track.Add(Direction * (Radius + 2. + Lift));
    }
    if (!FApp::CanEverRender()) return;
    if (!Signal.IsValid())
    {
        Signal = Shape(Body.Get(), bTrunk ? 3.6 : 2.7);
        Renderer->Illuminate(Signal.Get(), FLinearColor(4.f,4.f,3.f));
    }
    for (int32 I = 0; I < Steps; ++I)
    {
        if (!Links.IsValidIndex(I)) Links.Add(Shape(Body.Get()));
        if (auto* Link = Links[I].Get())
        {
            Link->SetRelativeTransform(Segment(Track[I], Track[I+1], bTrunk ? 1.22 : .77));
            Renderer->Illuminate(Link, bTrunk ? Gold : Ice);
        }
    }
    Step(0.f);
}

void UOpenUIRouteArcBinding::Step(float Seconds)
{
    if (!bVisible || !Signal.IsValid()) return;
    Travel += Seconds * .55;
    for (int32 I = 0; I < Links.Num(); ++I)
        if (Links[I].IsValid()) Links[I]->SetVisibility(I < Travel * GlobeScene::Steps);
    const double Cursor = FMath::Fmod(Travel, 1.) * GlobeScene::Steps;
    const int32 I = FMath::Min(GlobeScene::Steps - 1, FMath::FloorToInt32(Cursor));
    Signal->SetRelativeLocation(FMath::Lerp(Track[I], Track[I+1], Cursor - I));
}
