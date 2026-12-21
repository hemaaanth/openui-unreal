#include "OpenUIWorldRenderer.h"
#include "OpenUISpatialBinding.h"
#include "OpenUIView.h"
#include "OpenUIWidgets.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"

using namespace OpenUIWidgets;

FString UOpenUIWorldProperties::ReadString(const FOpenUIWorldNode& Node, const FString& Property)
{
    return String(Node.Props, *Property);
}

double UOpenUIWorldProperties::ReadNumber(const FOpenUIWorldNode& Node, const FString& Property)
{
    double Value = 0;
    if (Node.Props) Node.Props->TryGetNumberField(Property, Value);
    return Value;
}

TArray<double> UOpenUIWorldProperties::ReadNumbers(const FOpenUIWorldNode& Node, const FString& Property)
{
    TArray<double> Result;
    for (const auto& Item : Array(Node.Props, *Property))
    {
        double Value = 0;
        if (Item) Item->TryGetNumber(Value);
        Result.Add(Value);
    }
    return Result;
}

TArray<FString> UOpenUIWorldProperties::ReadStrings(const FOpenUIWorldNode& Node, const FString& Property)
{
    TArray<FString> Result;
    for (const auto& Item : Array(Node.Props, *Property))
    {
        FString Value;
        if (Item) Item->TryGetString(Value);
        Result.Add(Value);
    }
    return Result;
}

UWorld* UOpenUIWorldBinding::GetWorld() const { return Renderer ? Renderer->GetWorld() : nullptr; }
void UOpenUIWorldBinding::Bind_Implementation(const FOpenUIWorldNode& Node) {}
void UOpenUIWorldBinding::Update_Implementation(const FOpenUIWorldNode& Node) {}
void UOpenUIWorldBinding::Unbind_Implementation() {}

UOpenUIWorldRenderer::UOpenUIWorldRenderer()
{
    PrimaryComponentTick.bCanEverTick = true;
    for (const TCHAR* Kind : { TEXT("BarChart"), TEXT("LineChart"), TEXT("Beacon"),
                               TEXT("Metric"), TEXT("TextContent"), TEXT("Callout") })
        Registry.Add(FName(Kind), UOpenUISpatialBinding::StaticClass());
}

void UOpenUIWorldRenderer::RegisterBinding(FName Component, TSubclassOf<UOpenUIWorldBinding> BindingClass)
{
    if (BindingClass && !BindingClass->HasAnyClassFlags(CLASS_Abstract)) Registry.Add(Component, BindingClass);
    else Registry.Remove(Component);
    if (auto Active = Slate.Pin()) Reconcile(Active->GetSnapshotRoot());
}

void UOpenUIWorldRenderer::RegisterAnchor(UOpenUIAnchorComponent* Anchor)
{
    if (IsValid(Anchor) && !Anchor->AnchorName.IsNone()) Anchors.Add(Anchor->AnchorName, Anchor);
}

FVector UOpenUIWorldRenderer::ResolveAnchor(FName Name, int32 FallbackIndex) const
{
    if (const auto* Anchor = Anchors.Find(Name); Anchor && Anchor->IsValid()) return (*Anchor)->GetComponentLocation();
    return ChartPad + FVector(0, FallbackIndex * 34., 0);
}

bool UOpenUIWorldRenderer::IsMobileAnchor(FName Name) const
{
    const auto* Anchor = Anchors.Find(Name);
    return Anchor && Anchor->IsValid() && (*Anchor)->bMobileCallout;
}

void UOpenUIWorldRenderer::AttachView(UOpenUIView* InView)
{
    if (auto Active = Slate.Pin()) Active->OnSnapshot.RemoveAll(this);
    if (View) View->OnCustomAction.RemoveDynamic(this, &UOpenUIWorldRenderer::Route);
    Slate.Reset();
    Reconcile(nullptr);
    View = InView;
    if (!View) return;
    if (GetWorld())
    {
        for (TActorIterator<AActor> It(GetWorld()); It; ++It)
        {
            TInlineComponentArray<UOpenUIAnchorComponent*> Found;
            It->GetComponents(Found);
            for (auto* Anchor : Found) RegisterAnchor(Anchor);
        }
    }
    auto Active = View->SlateView();
    Slate = Active;
    Active->OnSnapshot.AddUObject(this, &UOpenUIWorldRenderer::Reconcile);
    View->OnCustomAction.AddDynamic(this, &UOpenUIWorldRenderer::Route);
    Reconcile(Active->GetSnapshotRoot());
}

void UOpenUIWorldRenderer::Route(const FString& Action, const FString& EventJson)
{
    if (Action != TEXT("tool_call")) OnAction.Broadcast(Action, EventJson);
}

void UOpenUIWorldRenderer::EndPlay(const EEndPlayReason::Type Reason)
{
    AttachView(nullptr);
    Super::EndPlay(Reason);
}

FOpenUIWorldNode UOpenUIWorldRenderer::GetNode(const FString& Key) const { return Nodes.FindRef(Key); }
UOpenUIWorldBinding* UOpenUIWorldRenderer::FindBinding(const FString& Key) const { return Bindings.FindRef(Key); }

namespace
{
    // Keep child order. A chart depends on the nested Series values, even if
    // its own flattened props did not change in the Slate patch batch.
    void IndexNode(const FValue& Value, TMap<FString, FOpenUIWorldNode>& Nodes,
                   TMap<FString, FValue>& Values, TArray<FString>& Order)
    {
        const auto Data = Object(Value);
        const FString Key = String(Data, TEXT("key"));
        const FString Type = String(Data, TEXT("type"));
        if (Key.IsEmpty() || Type.IsEmpty() || Values.Contains(Key)) return;
        Values.Add(Key, Value);
        FOpenUIWorldNode Node;
        Node.Key = Key;
        Node.Component = OpenUIWorldName(Type);
        Node.Props = Object(Data->TryGetField(TEXT("props")));
        Node.Anchor = OpenUIWorldName(String(Node.Props, TEXT("anchor")));
        auto Visit = [&](const FValue& Child)
        {
            const FString Id = String(Object(Child), TEXT("key"));
            if (Id.IsEmpty()) return;
            IndexNode(Child, Nodes, Values, Order);
            if (Values.Contains(Id)) Node.ChildKeys.Add(Id);
        };
        if (Node.Props)
        {
            for (const auto& Pair : Node.Props->Values)
            {
                const FValues* Items = nullptr;
                if (Pair.Value && Pair.Value->TryGetArray(Items))
                {
                    for (const auto& Item : *Items) Visit(Item);
                }
                else Visit(Pair.Value);
            }
        }
        Nodes.Add(Key, MoveTemp(Node));
        Order.Add(Key);
    }
}

void UOpenUIWorldRenderer::Reconcile(const FValue& Root)
{
    // A null root is a real request to remove the current bindings.
    PendingRoot = Root;
    bPendingSnapshot = true;
    FlushPending();
}

void UOpenUIWorldRenderer::FlushPending()
{
    if (bReconciling || !bPendingSnapshot) return;
    TGuardValue<bool> Guard(bReconciling, true);
    // Coalesce changes from Bind, Update and Unbind into one follow-up pass.
    // If the follow-up also writes, resume on the next snapshot or tick.
    for (int32 Pass = 0; Pass < 2 && bPendingSnapshot; ++Pass)
    {
        bPendingSnapshot = false;
        const FValue Current = MoveTemp(PendingRoot);
        ApplySnapshot(Current);
    }
}

void UOpenUIWorldRenderer::ApplySnapshot(const FValue& Root)
{
    TMap<FString, FValue> Values;
    TArray<FString> Order;
    Nodes.Reset();
    IndexNode(Root, Nodes, Values, Order);
    Alert = TEXT("nominal");
    for (const FString& Key : Order)
    {
        const auto& Node = Nodes[Key];
        if (Node.Component != TEXT("Callout")) continue;
        const auto Severity = String(Node.Props, TEXT("severity"));
        if (Severity == TEXT("critical") || Severity == TEXT("resolved")) Alert = Severity;
        if (Alert == TEXT("critical")) break;
    }
    auto Factory = [this](const FString& Key) -> UClass*
    {
        const auto* Node = Nodes.Find(Key);
        if (!Node) return nullptr;
        UClass* Class = Registry.FindRef(Node->Component).Get();
        if (Class == UOpenUISpatialBinding::StaticClass() && Node->Component == TEXT("TextContent") &&
            Node->Anchor.IsNone()) return nullptr;
        return Class;
    };
    for (auto It = Bindings.CreateIterator(); It; ++It)
    {
        const FString& Key = It.Key();
        if (Factory(Key) != It.Value()->GetClass() ||
            OpenUIWorldName(String(Object(Previous.FindRef(Key)), TEXT("type"))) != Nodes[Key].Component)
        {
            It.Value()->Unbind();
            It.RemoveCurrent();
        }
    }
    for (const FString& Key : Order)
    {
        UClass* Class = Factory(Key);
        if (!Class) continue;
        const auto& Node = Nodes[Key];
        auto* Binding = FindBinding(Key);
        if (!Binding)
        {
            Binding = NewObject<UOpenUIWorldBinding>(this, Class);
            Binding->Renderer = this;
            Bindings.Add(Key, Binding);
            Binding->Bind(Node);
            UE_LOG(LogTemp, Display, TEXT("OPENUI_WORLD_SPAWN type=%s key=%s anchor=%s frame=%d"),
                *Node.Component.ToString(), *Key, *Node.Anchor.ToString(), StoryFrame);
        }
        else if (const auto Old = Previous.FindRef(Key); Old && *Old == *Values[Key]) continue;
        Binding->Update(Node);
    }
    Previous = MoveTemp(Values);
}

int32 UOpenUIWorldRenderer::BarCount() const
{
    int32 Total = 0;
    for (const auto& Pair : Bindings) Total += Pair.Value->BarCount();
    return Total;
}

int32 UOpenUIWorldRenderer::CountType(FName Component) const
{
    int32 Total = 0;
    for (const auto& Pair : Bindings) if (Nodes[Pair.Key].Component == Component) ++Total;
    return Total;
}

void UOpenUIWorldRenderer::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
    Advance(DeltaTime);
}

void UOpenUIWorldRenderer::Advance(float Seconds)
{
    if (bReconciling) return;
    FlushPending();
    TGuardValue<bool> Guard(bReconciling, true);
    for (const auto& Pair : Bindings) Pair.Value->Step(Seconds);
}

void UOpenUIWorldRenderer::Illuminate(UStaticMeshComponent* Mesh, FLinearColor Tint)
{
    if (!Mesh || !FApp::CanEverRender()) return;
    if (!White)
    {
        const uint8 Pixel[] = {255, 255, 255, 255};
        White = UTexture2D::CreateTransient(1, 1, PF_B8G8R8A8, NAME_None, TConstArrayView64<uint8>(Pixel, 4));
        if (White) White->UpdateResource();
        // Use the same unlit surface as an opaque 3D widget.
        auto* Surface = NewObject<UWidgetComponent>(this);
        Surface->SetBlendMode(EWidgetBlendMode::Opaque);
        Surface->SetTwoSided(true);
        Glow = Surface->GetMaterial(0);
    }
    auto* Material = Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(0));
    if (!Material)
    {
        Material = Mesh->CreateDynamicMaterialInstance(0, Glow);
        if (Material && Glow) Material->SetTextureParameterValue(TEXT("SlateUI"), White);
    }
    if (Material) Material->SetVectorParameterValue(Glow ? TEXT("TintColorAndOpacity") : TEXT("Color"), Tint);
}
