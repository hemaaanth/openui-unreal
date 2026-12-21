#pragma once

#include "OpenUIWorldRenderer.h"
#include "OpenUISpatialBinding.generated.h"

class UPointLightComponent;
class UWidgetComponent;
class STextBlock;
class SBorder;

// A streamed label can be longer than the engine name table allows.
// An invalid name follows the same path as an unmatched anchor.
inline FName OpenUIWorldName(const FString& Label)
{
    return Label.Len() < NAME_SIZE ? FName(*Label) : FName();
}

struct FOpenUIWorldPart
{
    TWeakObjectPtr<AActor> Actor;
    TWeakObjectPtr<UStaticMeshComponent> Mesh;
    TWeakObjectPtr<UPointLightComponent> Light;
    TWeakObjectPtr<UWidgetComponent> Sign;
    TSharedPtr<STextBlock> Label;
    TSharedPtr<SBorder> Plate;
    FString LastCaption;
    FString TickLabel;
    FString Unit;
    bool bHead = false;
    FName Anchor;
    int32 Index = 0;
    int32 Series = 0;
    double Target = 0;
    double Value = 0;
    double Offset = 0;
    bool bGap = false;
    bool bWatch = false;

    void Destroy();
};

// A chart owns a pool of actors. Growing a series only appends its new parts.
UCLASS()
class UOpenUISpatialBinding : public UOpenUIWorldBinding
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="OpenUI|Charts")
    double WarnAt = 80.;

    virtual void Update_Implementation(const FOpenUIWorldNode& Node) override;
    virtual void Unbind_Implementation() override;
    virtual void Step(float Seconds) override;
    virtual int32 BarCount() const override;
    virtual AActor* ActorAt(int32 Index) const override;
    virtual double TargetAt(int32 Index) const override;
private:
    FOpenUIWorldPart& MakePart(int32 Index, bool bLight);
    void SetSign(FOpenUIWorldPart& Part, const FString& Caption, float Width);
    TArray<FOpenUIWorldPart> Parts;
    FName Kind;
    float Age = 0;
    float Alarm = 0;
    float Clear = 0;
};
