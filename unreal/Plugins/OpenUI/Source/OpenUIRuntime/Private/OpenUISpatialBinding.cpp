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
    Plate.Reset();
}

int32 UOpenUISpatialBinding::BarCount() const { return Kind == TEXT("BarChart") ? Parts.Num() : 0; }
AActor* UOpenUISpatialBinding::ActorAt(int32 Index) const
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
    if (Part.Sign.IsValid() && Part.LastCaption.Equals(Caption, ESearchCase::CaseSensitive)) return;
    Part.LastCaption = Caption;
    if (!Part.Sign.IsValid())
    {
        auto* Sign = NewObject<UWidgetComponent>(Part.Actor.Get());
        Part.Sign = Sign;
        Sign->SetWidgetSpace(EWidgetSpace::World);
        Sign->SetBlendMode(EWidgetBlendMode::Opaque);
        Sign->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Sign->SetWindowFocusable(false);
        Sign->SetCastShadow(false);

        Sign->SetWorldScale3D(FVector(.2));
        Sign->RegisterComponent();
        Sign->SetSlateWidget(
            SAssignNew(Part.Plate, SBorder).BorderImage(WhiteBrush()).BorderBackgroundColor(Night)
            .HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(0)
            [ SAssignNew(Part.Label, STextBlock).Font(Font(28, true)).ColorAndOpacity(Ink) ]);
    }
    Part.Sign->SetDrawSize(FVector2D(Width * 5, 64));
    Part.Label->SetText(FText::FromString(Caption));
}

void UOpenUISpatialBinding::Update_Implementation(const FOpenUIWorldNode& Node)
{
    Kind = Node.Component;
    if (!GetWorld()) return;
    if (Kind == TEXT("Callout") && Node.Anchor.IsNone())
    {
        Unbind_Implementation();
        return;
    }
    const bool bBars = Kind == TEXT("BarChart");
    if (bBars || Kind == TEXT("LineChart"))
    {
        const auto Labels = UOpenUIWorldProperties::ReadStrings(Node, TEXT("labels"));
        int32 Count = 0;
        for (int32 J = 0; J < Node.ChildKeys.Num(); ++J)
        {
            const auto Series = Renderer->GetNode(Node.ChildKeys[J]);
            const auto& Values = Array(Series.Props, TEXT("values"));
            const FString Category = String(Series.Props, TEXT("category"));
            int32 Slash = INDEX_NONE;
            const FString Unit = Category.FindLastChar(TEXT('/'), Slash)
                ? Category.Mid(Slash + 1).TrimStartAndEnd() : FString();
            for (int32 I = 0; I < FMath::Min(Labels.Num(), Values.Num()) && Count < 128; ++I)
            {
                auto& Part = MakePart(Count++, bBars);
                Part.Index = I;
                Part.Series = J;
                Part.TickLabel = Labels[I];
                Part.Unit = Unit;
                Part.bHead = I + 1 == Values.Num();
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
        if (bBeacon)
        {
            SetSign(Part, String(Node.Props, TEXT("label")), 21);
            if (auto* Lamp = Part.Light.Get())
            {
                Lamp->SetCastShadows(Part.bWatch);
                Lamp->SetAttenuationRadius(Part.bWatch ? 154.f : 68.f);
                Lamp->SetSourceRadius(Part.bWatch ? 2.f : 6.f);
            }
        }
        else if (Kind == TEXT("Callout"))
        {
            SetSign(Part, String(Node.Props, TEXT("title")), 71);
            if (Part.Plate)
            {
                const bool bCritical = String(Node.Props, TEXT("severity")) == TEXT("critical");
                Part.Plate->SetBorderBackgroundColor(FSlateColor(bCritical ?
                    FLinearColor(.66f, .022f, .008f) : FLinearColor(.005f, .31f, .35f)));
            }
        }
        else if (Kind == TEXT("Metric"))
        {
            Part.Target = UOpenUIWorldProperties::ReadNumber(Node, TEXT("value"));
            SetSign(Part, String(Node.Props, TEXT("label")) + TEXT("    ") +
                FString::SanitizeFloat(Part.Target, 0) + TEXT(" ") + String(Node.Props, TEXT("unit")), 75);
            if (Part.Label) Part.Label->SetColorAndOpacity(FSlateColor(Mint));
        }
        else
        {
            FString Caption = String(Node.Props, TEXT("text"));
            const bool bMobile = Renderer->IsMobileAnchor(Part.Anchor);
            if (bMobile)
            {
                // The HUD retains the transcript. Show the current sentence on the actor.
                const int32 Split = Caption.Find(TEXT(". "), ESearchCase::CaseSensitive, ESearchDir::FromEnd);
                if (Split >= 0 && Split + 2 < Caption.Len()) Caption = Caption.Mid(Split + 2);
            }
            SetSign(Part, Caption, bMobile ? 128.f : 104.f);
        }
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
    FRotator Look = (FVector::ZeroVector - Eye).Rotation();
    if (auto* PC = GetWorld()->GetFirstPlayerController()) PC->GetPlayerViewPoint(Eye, Look);
    const FLinearColor Cyan(.004f, .73f, 1.f), Red(2.35f, .018f, .005f), Amber(1.9f, .75f, .06f);
    const FVector Right = Look.RotateVector(FVector::RightVector);
    const FVector Up = Look.RotateVector(FVector::UpVector);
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
        FVector SignAt = Base;
        FVector LightAt = Base + FVector(-11, 0, 16);
        const bool bMobile = Renderer->IsMobileAnchor(Part.Anchor) &&
            (Kind == TEXT("Metric") || Kind == TEXT("TextContent"));
        bool bShowMesh = !Part.bGap && !bMobile;
        if (Kind == TEXT("BarChart"))
        {
            const FLinearColor Palette[] = {Cyan, Amber, FLinearColor(.13f,.36f,1.f)};
            Tint = Palette[Part.Series % 3];
            if (Part.Target >= WarnAt) Tint = FMath::Lerp(FMath::Lerp(Amber, Red, Alarm), Cyan, Clear);
            At += FVector(0, Part.Offset, Part.Value * .5);
            Size = FVector(14., 14., FMath::Max(.1, FMath::Abs(Part.Value)));
            Power = FMath::Clamp(static_cast<float>(FMath::Abs(Part.Value)) * .018f, .01f, 1.6f);
            LightAt.Y += Part.Offset;
            SignAt = Base + FVector(0, Part.Offset, Part.Value + 9.);
            SetSign(Part, FString::FromInt(FMath::RoundToInt(Part.Value)), 21);
        }
        else if (Kind == TEXT("LineChart"))
        {
            Tint = Amber;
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
            SignAt = Point + FVector(0, 0, 11);
            FString Tick = Part.TickLabel;
            if (Part.bHead)
            {
                const FString Number = FString::FromInt(FMath::RoundToInt(Part.Value));
                Tick = Part.Unit.IsEmpty() ? Number : Part.TickLabel + TEXT("   /   ") + Number + TEXT(" ") + Part.Unit;
            }
            SetSign(Part, Tick, Part.bHead ? 57.f : 18.f);
            if (Part.Label) Part.Label->SetColorAndOpacity(FSlateColor(Gold));
            Last = Point;
            bLastValid = !Part.bGap;
        }
        else if (Kind == TEXT("Beacon"))
        {
            const float Flash = Part.bWatch ? Alarm : 0.f;
            if (Part.bWatch) Tint = FMath::Lerp(FMath::Lerp(Amber, Red, Flash), Cyan, Clear);
            Power = .55f + Pulse * .65f + Flash * (3.f + Pulse * 15.f);
            At.X -= 37;
            if (Part.bWatch) At.Y += 13;
            LightAt = Part.bWatch ? Base + FVector(12,-18,24) : At + FVector(-5,0,11);
            Size = FVector(2., 2., (13. + Flash * (22. + Pulse * 12.)) * FMath::Min(1.f, Age * 3.f));
            At.Z += Size.Z * .5;
            SignAt = At + FVector(0, 0, Size.Z * .5 + 9.);
        }
        else if (Kind == TEXT("Callout"))
        {
            SignAt = Base + FVector(0, 0, 61) + Right * 40.;
            bShowMesh = false;
        }
        else if (!bMobile)
        {
            Size = FVector(1., Kind == TEXT("Metric") ? 75. : 104., 1.);
            At.Z += 2;
            SignAt = At + FVector(0, 0, 9.5);
        }
        Mesh->SetVisibility(bShowMesh);
        Mesh->SetWorldLocationAndRotation(At, Rotation);
        Mesh->SetWorldScale3D(Size / 100.);
        if (bShowMesh) Renderer->Illuminate(Mesh, Tint);
        if (auto* Light = Part.Light.Get())
        {
            Light->SetWorldLocation(LightAt);
            Light->SetLightColor(Tint);
            Light->SetIntensity(Part.bGap ? 0.f : Power);
        }
        if (auto* Sign = Part.Sign.Get())
        {
            Sign->SetVisibility(!Part.bGap && !Part.LastCaption.IsEmpty());
            if (bMobile)
            {
                // Keep both lines legible during dolly moves. Pull them forward
                // along the view ray so they cannot sink through the table.
                const double Depth = FVector::DotProduct(Base - Eye, Look.Vector());
                const double Scale = FMath::Clamp(Depth / 590., .45, 1.6);
                const double Drop = Kind == TEXT("Metric") ? 29. : 43.;
                SignAt = Eye + (Base - Eye - Up * (Drop * Scale)) * .66;
                Sign->SetWorldScale3D(FVector(.2 * Scale * .66));
                Sign->SetWorldLocationAndRotation(SignAt, (-Look.Vector()).Rotation());
            }
            else Sign->SetWorldLocationAndRotation(SignAt, (Eye - SignAt).Rotation());
        }
    }
}
