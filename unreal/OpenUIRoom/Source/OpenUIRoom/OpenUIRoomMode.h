#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "OpenUIRoomMode.generated.h"

class ACameraActor;
class UOpenUIView;
class UOpenUIStreamPlayer;
class STextBlock;
class SWidget;

UCLASS()
class AOpenUIRoomMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    AOpenUIRoomMode();
    virtual void StartPlay() override;
};

UCLASS()
class AOpenUIRoomStage : public AActor
{
    GENERATED_BODY()
public:
    AOpenUIRoomStage();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
    void BuildRoom();
    void MoveCamera();
    void ScriptedInput();
    UFUNCTION()
    void OnMessage(const FString& Message);

    UPROPERTY(Transient)
    TObjectPtr<UOpenUIView> View;
    UPROPERTY(Transient)
    TObjectPtr<UOpenUIStreamPlayer> Replay;
    UPROPERTY(Transient)
    TObjectPtr<ACameraActor> Camera;

    TSharedPtr<SWidget> Screen;
    TSharedPtr<STextBlock> Caption;
    FString FramesDir;
    FString Assistant;
    int32 Frame = -60;
    int32 FrameCount = 960;
    bool bFlat = false;
};
