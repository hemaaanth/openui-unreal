#pragma once

#include "OpenUIWorldRenderer.h"
#include "OpenUIGlobeBindings.generated.h"

class UWidgetComponent;
class UStaticMeshComponent;
class UPointLightComponent;
class STextBlock;

// These bindings belong to the host game. The plugin has no geography code.
UCLASS(Abstract)
class UOpenUIGlobePart : public UOpenUIWorldBinding
{
    GENERATED_BODY()
public:
    virtual void Bind_Implementation(const FOpenUIWorldNode& Node) override;
    virtual void Unbind_Implementation() override;
    virtual AActor* ActorAt(int32 Index) const override;
protected:
    TWeakObjectPtr<AActor> Body;
};

UCLASS()
class UOpenUIGlobeBinding : public UOpenUIGlobePart
{
    GENERATED_BODY()
public:
    virtual void Bind_Implementation(const FOpenUIWorldNode& Node) override;
    virtual void Update_Implementation(const FOpenUIWorldNode& Node) override;
    virtual void Step(float Seconds) override;
    virtual double TargetAt(int32 Index) const override { return Longitude; }
private:
    double Longitude = 0;
    double Degrees = 0;
};

UCLASS()
class UOpenUIGeoPinBinding : public UOpenUIGlobePart
{
    GENERATED_BODY()
public:
    virtual void Bind_Implementation(const FOpenUIWorldNode& Node) override;
    virtual void Update_Implementation(const FOpenUIWorldNode& Node) override;
    virtual void Step(float Seconds) override;
private:
    TWeakObjectPtr<UStaticMeshComponent> Dot;
    TWeakObjectPtr<USceneComponent> Ripple;
    TWeakObjectPtr<UPointLightComponent> Lamp;
    TWeakObjectPtr<UWidgetComponent> Plate;
    TSharedPtr<STextBlock> Label;
    double Age = 0;
};

UCLASS()
class UOpenUIRouteArcBinding : public UOpenUIGlobePart
{
    GENERATED_BODY()
public:
    virtual void Update_Implementation(const FOpenUIWorldNode& Node) override;
    virtual void Step(float Seconds) override;
private:
    TArray<TWeakObjectPtr<UStaticMeshComponent>> Links;
    TWeakObjectPtr<UStaticMeshComponent> Signal;
    TArray<FVector> Track;
    double Travel = 0;
    bool bVisible = false;
};

namespace GlobeScene
{
    void Register(UOpenUIWorldRenderer* Spatial, UOpenUIView* View);
    void BuildSky(AActor* Stage, UOpenUIWorldRenderer* Spatial);
}
