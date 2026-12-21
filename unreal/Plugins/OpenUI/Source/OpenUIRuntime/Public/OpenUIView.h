#pragma once

#include "CoreMinimal.h"
#include "Components/Widget.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "OpenUIView.generated.h"

class SOpenUIView;
class FJsonObject;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOpenUIMessage, const FString&, Message);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOpenUIUrl, const FString&, Url);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOpenUIAction, const FString&, Action, const FString&, EventJson);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOpenUIStreamState, int32, BytesReceived, bool, bEnded);

UCLASS(BlueprintType, meta=(DisplayName="OpenUI View"))
class OPENUIRUNTIME_API UOpenUIView : public UWidget
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintCallable, Category="OpenUI")
    void SetLibraryJson(const FString& Json);
    UFUNCTION(BlueprintCallable, Category="OpenUI")
    void SetToolResult(const FString& Tool, const FString& Json);
    UFUNCTION(BlueprintCallable, Category="OpenUI")
    void PushChunk(const TArray<uint8>& Bytes);
    UFUNCTION(BlueprintCallable, Category="OpenUI")
    void EndStream();
    UFUNCTION(BlueprintCallable, Category="OpenUI")
    void ResetStream();

    // Use the node key, e.g. "gain" for gain = Slider(...).
    UFUNCTION(BlueprintCallable, Category="OpenUI")
    bool SetControlValue(const FString& NodeKey, const FString& Value);

    UPROPERTY(BlueprintAssignable, Category="OpenUI")
    FOpenUIMessage OnToAssistant;
    UPROPERTY(BlueprintAssignable, Category="OpenUI")
    FOpenUIUrl OnOpenUrl;
    UPROPERTY(BlueprintAssignable, Category="OpenUI")
    FOpenUIAction OnCustomAction;
    UPROPERTY(BlueprintAssignable, Category="OpenUI")
    FOpenUIStreamState OnStreamState;

    TSharedRef<SOpenUIView> SlateView();
    void PushBytes(TConstArrayView<uint8> Bytes);
    virtual void ReleaseSlateResources(bool bReleaseChildren) override;
protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
private:
    void Receive(const FString& Kind, const TSharedPtr<FJsonObject>& Event);
    TSharedPtr<SOpenUIView> Native;
    FString Library;
    int32 Received = 0;
};

UCLASS(BlueprintType)
class OPENUIRUNTIME_API UOpenUIStreamPlayer : public UObject
{
    GENERATED_BODY()
public:
    // Call Advance once per simulation tick. No timer or wall clock is involved.
    UFUNCTION(BlueprintCallable, Category="OpenUI")
    bool Load(UOpenUIView* View, const FString& StreamFile, int32 BytesPerTick = 3);
    UFUNCTION(BlueprintCallable, Category="OpenUI")
    bool Advance();

    UPROPERTY(BlueprintReadOnly, Category="OpenUI")
    int32 Position = 0;
    UPROPERTY(BlueprintReadOnly, Category="OpenUI")
    int32 TotalBytes = 0;
private:
    UPROPERTY(Transient)
    TObjectPtr<UOpenUIView> Target;
    TArray<uint8> Recording;
    int32 Step = 1;
};

UCLASS()
class OPENUIRUNTIME_API UOpenUIBlueprintLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
    // Both paths are relative to Content.
    UFUNCTION(BlueprintCallable, Category="OpenUI")
    static UOpenUIStreamPlayer* PlayRecording(UOpenUIView* View,
        const FString& LibraryFile, const FString& StreamFile, int32 BytesPerTick = 3);
};
