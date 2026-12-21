#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "OpenUIGlobe.generated.h"

class UOpenUIView;
class UOpenUIWorldRenderer;
class ACameraActor;
class SWidget;
class STextBlock;

UCLASS()
class AOpenUIGlobe : public AActor
{
    GENERATED_BODY()
public:
    AOpenUIGlobe();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
    void MoveLens();
    void Feed();
    void ScriptedInput();
    void LogState() const;

    UPROPERTY(Transient)
    TObjectPtr<UOpenUIWorldRenderer> Spatial;
    UPROPERTY(Transient)
    TObjectPtr<UOpenUIView> View;
    UPROPERTY(Transient)
    TObjectPtr<ACameraActor> Camera;
    TSharedPtr<SWidget> Hud;
    TSharedPtr<STextBlock> Status;
    TArray<uint8> Recording;
    FString FramesDir;
    int32 Frame = -60;
    int32 FrameCount = 780;
    int32 Position = 0;
};
