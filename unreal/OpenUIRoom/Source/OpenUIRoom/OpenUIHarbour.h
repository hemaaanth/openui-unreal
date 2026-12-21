#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "OpenUIHarbour.generated.h"

class ACameraActor;
class UOpenUIView;
class UOpenUIWorldRenderer;
class UPointLightComponent;
class USpotLightComponent;
class URectLightComponent;
class UMaterialInterface;
class USceneComponent;
class UStaticMeshComponent;
class SWidget;
class STextBlock;

UCLASS()
class AOpenUIHarbour : public AActor
{
    GENERATED_BODY()
public:
    AOpenUIHarbour();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
    void BuildTable();
    void BuildDrone();
    void UpdateScene();
    void FeedRecording();
    void Fly();
    void DrawRoute(double Travel);
    void Telemetry(int32 Distance);
    UFUNCTION()
    void Dispatch(const FString& Action, const FString& EventJson);
    UFUNCTION()
    void Report(const FString& Message);

    UPROPERTY(Transient)
    TObjectPtr<UOpenUIWorldRenderer> Spatial;
    UPROPERTY(Transient)
    TObjectPtr<UOpenUIView> View;
    UPROPERTY(Transient)
    TObjectPtr<ACameraActor> Camera;
    UPROPERTY(Transient)
    TObjectPtr<AActor> Drone;
    UPROPERTY(Transient)
    TObjectPtr<UMaterialInterface> Surface;
    UPROPERTY(Transient)
    TObjectPtr<USpotLightComponent> Searchlight;
    UPROPERTY(Transient)
    TObjectPtr<URectLightComponent> KeyLight;
    UPROPERTY(Transient)
    TObjectPtr<UPointLightComponent> Wave;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UStaticMeshComponent>> Route;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UPointLightComponent>> Wash;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UStaticMeshComponent>> Trim;

    TSharedPtr<SWidget> Hud;
    TSharedPtr<STextBlock> Status;
    TArray<uint8> Recording;
    FString FramesDir;
    int32 Frame = -60;
    int32 FrameCount = 1170;
    int32 Position = 0;
    int32 LaunchFrame = -1;
    int32 Remaining = 360;
    FVector Landing = FVector::ZeroVector;
    float Dolly = 0;
    float Alarm = 0;
    float Sweep = 0;
    bool bReported = false;
};
