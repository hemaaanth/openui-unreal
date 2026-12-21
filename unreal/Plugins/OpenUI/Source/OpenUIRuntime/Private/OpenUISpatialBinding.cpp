#include "OpenUISpatialBinding.h"
#include "OpenUIWidgets.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/App.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Text/STextBlock.h"

using namespace OpenUIWidgets;

void FOpenUIWorldPart::Destroy()
{
    if (Actor.IsValid()) Actor->Destroy();
    Label.Reset();
}

int32 UOpenUISpatialBinding::BarCount() const { return Kind == TEXT("BarChart") ? Parts.Num() : 0; }
AActor* UOpenUISpatialBinding::BarAt(int32 Index) const
{
    return Parts.IsValidIndex(Index) ? Parts[Index].Actor.Get() : nullptr;
}

double UOpenUISpatialBinding::TargetAt(int32 Index) const
{
    return Parts.IsValidIndex(Index) ? Parts[Index].Target : 0;
}

void UOpenUISpatialBinding::Unbind_Implementation()
{
    for (auto& Part : Parts) Part.Destroy();
    Parts.Reset();
}

FOpenUIWorldPart& UOpenUISpatialBinding::MakePart(int32 Index, bool bLight)
{
    if (Parts.IsValidIndex(Index)) return Parts[Index];
    auto& Part = Parts.AddDefaulted_GetRef();
    auto* Owner = GetWorld()->SpawnActor<AActor>();
    if (!Owner) return Part;
    Part.Actor = Owner;
    auto* Mesh = NewObject<UStaticMeshComponent>(Owner);
    Part.Mesh = Mesh;
    Owner->SetRootComponent(Mesh);
    Mesh->SetMobility(EComponentMobility::Movable);
    Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetWorldScale3D(FVector(.001));
    Mesh->RegisterComponent();
    if (bLight)
    {
        auto* Light = NewObject<UPointLightComponent>(Owner);
        Part.Light = Light;
        Light->SetMobility(EComponentMobility::Movable);
        Light->SetIntensityUnits(ELightUnits::Candelas);
        Light->SetCastShadows(false);
        Light->SetAttenuationRadius(104);
        Light->SetSourceRadius(6);
        Light->RegisterComponent();
    }
    return Part;
}

void UOpenUISpatialBinding::SetSign(FOpenUIWorldPart& Part, const FString& Caption, float Width)
{
    if (!Part.Actor.IsValid() || !FApp::CanEverRender()) return;
    if (!Part.Sign.IsValid())
    {
        auto* Sign = NewObject<UWidgetComponent>(Part.Actor.Get());
        Part.Sign = Sign;
        Sign->SetWidgetSpace(EWidgetSpace::World);
        Sign->SetBlendMode(EWidgetBlendMode::Opaque);
        Sign->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Sign->SetWindowFocusable(false);
        Sign->SetCastShadow(false);
        Sign->SetDrawSize(FVector2D(Width * 5, 64));
        Sign->SetWorldScale3D(FVector(.2));
        Sign->RegisterComponent();
        Sign->SetSlateWidget(
            SNew(SBorder).BorderImage(WhiteBrush()).BorderBackgroundColor(Night)
            .HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(0)
            [ SAssignNew(Part.Label, STextBlock).Font(Font(28, true)).ColorAndOpacity(Ink) ]);
    }
    Part.Label->SetText(FText::FromString(Caption));
}

void UOpenUISpatialBinding::Update_Implementation(const FOpenUIWorldNode& Node)
{
    Kind = Node.Component;
    if (!GetWorld() || Kind == TEXT("Callout")) return;
    const bool bBars = Kind == TEXT("BarChart");
    if (bBars || Kind == TEXT("LineChart"))
    {
        const auto Labels = UOpenUIWorldProperties::ReadStrings(Node, TEXT("labels"));
        int32 Count = 0;
        for (int32 J = 0; J < Node.ChildKeys.Num(); ++J)
        {
            const auto Series = Renderer->GetNode(Node.ChildKeys[J]);
            const auto& Values = Array(Series.Props, TEXT("values"));
            for (int32 I = 0; I < FMath::Min(Labels.Num(), Values.Num()) && Count < 128; ++I)
            {
                auto& Part = MakePart(Count++, bBars);
                Part.Index = I;
                Part.Series = J;
                Part.Anchor = bBars ? OpenUIWorldName(Labels[I]) : FName(TEXT("Ribbon"));
                Part.Offset = bBars ? (J - .5 * (Node.ChildKeys.Num() - 1)) * 17. : J * 9.;
                double Value = 0;
                Part.bGap = !Values[I]->TryGetNumber(Value) || !FMath::IsFinite(Value);
                Part.Target = Part.bGap ? 0 : Value;
            }
        }
        while (Parts.Num() > Count) Parts.Pop().Destroy();
    }
    else
    {
        const bool bBeacon = Kind == TEXT("Beacon");
        auto& Part = MakePart(0, bBeacon);
        Part.Anchor = Node.Anchor;
        Part.bWatch = String(Node.Props, TEXT("status")) == TEXT("watch");
        if (bBeacon) SetSign(Part, String(Node.Props, TEXT("label")), 23);
        else if (Kind == TEXT("Metric"))
        {
            Part.Target = UOpenUIWorldProperties::ReadNumber(Node, TEXT("value"));
            SetSign(Part, String(Node.Props, TEXT("label")) + TEXT("    ") +
                FString::SanitizeFloat(Part.Target, 0) + TEXT(" ") + String(Node.Props, TEXT("unit")), 88);
        }
        else SetSign(Part, String(Node.Props, TEXT("text")), 111);
    }
    Step(0);
}

void UOpenUISpatialBinding::Step(float Seconds)
{
    if (Parts.IsEmpty() || !GetWorld()) return;
    Age += Seconds;
    Alarm = FMath::FInterpTo(Alarm, Renderer->Alert == TEXT("critical") ? 1.f : 0.f, Seconds, 4.f);
    Clear = FMath::FInterpTo(Clear, Renderer->Alert == TEXT("resolved") ? 1.f : 0.f, Seconds, 4.f);
    FVector Eye(-400, 0, 400);
    FRotator Look;
    if (auto* PC = GetWorld()->GetFirstPlayerController()) PC->GetPlayerViewPoint(Eye, Look);
    const FLinearColor Cyan(.015f, .89f, 1.f), Red(2.8f, .044f, .014f), Amber(1.9f, .75f, .06f);
    const float Pulse = .5f + .5f * FMath::Sin(Age * (3.f + 6.f * Alarm));
    FVector Last = FVector::ZeroVector;
    bool bLastValid = false;
    for (auto& Part : Parts)
    {
        auto* Mesh = Part.Mesh.Get();
        if (!Mesh) continue;
        const FVector Base = Renderer->ResolveAnchor(Part.Anchor, Part.Index);
        Part.Value = FMath::FInterpTo(Part.Value, FMath::Clamp(Part.Target * Renderer->HeightScale, -200., 200.), Seconds, 6.);
        FLinearColor Tint = Cyan;
        FVector At = Base;
        FVector Size(1);
        FRotator Rotation = FRotator::ZeroRotator;
        float Power = 2.f;
        if (Kind == TEXT("BarChart"))
        {
            const FLinearColor Palette[] = {FLinearColor(.025f,.62f,.54f), Amber, FLinearColor(.13f,.36f,1.f)};
            Tint = FMath::Lerp(Palette[Part.Series % 3], Cyan, Clear);
            Tint = FMath::Lerp(Tint, Red, Alarm * (Part.Target >= 80 ? 1.f : .12f));
            At += FVector(0, Part.Offset, Part.Value * .5);
            Size = FVector(14., 14., FMath::Max(.1, FMath::Abs(Part.Value)));
            Power = FMath::Clamp(static_cast<float>(FMath::Abs(Part.Value)) * .07f, .01f, 7.f);
        }
        else if (Kind == TEXT("LineChart"))
        {
            Tint = FMath::Lerp(Amber, Cyan, Clear);
            const FVector Point = Base + FVector(Part.Offset, 47. * Part.Index, Part.Value * 2.);
            if (Part.Index == 0 || !bLastValid)
            {
                At = Point;
                Size = FVector(3.2);
            }
            else
            {
                At = (Last + Point) * .5;
                Size = FVector((Point - Last).Size() + 1., 2.3, 3.);
                Rotation = (Point - Last).Rotation();
            }
            Last = Point;
            bLastValid = !Part.bGap;
        }
        else if (Kind == TEXT("Beacon"))
        {
            const float Flash = Part.bWatch ? Alarm : 0.f;
            if (Part.bWatch) Tint = FMath::Lerp(FMath::Lerp(Amber, Red, Flash), Cyan, Clear);
            Power = 1.3f + Pulse * (1.f + Flash * 12.f);
            At.X -= 37;
            Size = FVector(2., 2., (13. + Flash * (22. + Pulse * 12.)) * FMath::Min(1.f, Age * 3.f));
            At.Z += Size.Z * .5;
        }
        else
        {
            Size = FVector(1., Kind == TEXT("Metric") ? 88. : 111., 1.);
            At.Z += 2;
        }
        Mesh->SetVisibility(!Part.bGap);
        Mesh->SetWorldLocationAndRotation(At, Rotation);
        Mesh->SetWorldScale3D(Size / 100.);
        Renderer->Illuminate(Mesh, Tint);
        if (auto* Light = Part.Light.Get())
        {
            Light->SetWorldLocation(FVector(At.X - 11., At.Y, Base.Z + 16.));
            Light->SetLightColor(Tint);
            Light->SetIntensity(Part.bGap ? 0.f : Power);
        }
        if (auto* Sign = Part.Sign.Get())
        {
            const FVector Position = At + FVector(0, 0, Size.Z * .5 + 9.);
            Sign->SetWorldLocationAndRotation(Position, (Eye - Position).Rotation());
        }
    }
}
