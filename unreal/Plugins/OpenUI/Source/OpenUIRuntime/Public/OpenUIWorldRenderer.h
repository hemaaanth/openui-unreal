#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "OpenUIWorldRenderer.generated.h"

class FJsonObject;
class FJsonValue;
class SOpenUIView;
class UOpenUIView;
class UOpenUIWorldRenderer;
class UMaterialInterface;
class UTexture2D;

UCLASS(ClassGroup=OpenUI, meta=(BlueprintSpawnableComponent))
class OPENUIRUNTIME_API UOpenUIAnchorComponent : public USceneComponent
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="OpenUI")
    FName AnchorName;
    // Stack the metric and spoken text below a moving actor.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="OpenUI")
    bool bMobileCallout = false;
};

USTRUCT(BlueprintType)
struct OPENUIRUNTIME_API FOpenUIWorldNode
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="OpenUI")
    FString Key;
    UPROPERTY(BlueprintReadOnly, Category="OpenUI")
    FName Component;
    UPROPERTY(BlueprintReadOnly, Category="OpenUI")
    FName Anchor;
    UPROPERTY(BlueprintReadOnly, Category="OpenUI")
    TArray<FString> ChildKeys;

    TSharedPtr<FJsonObject> Props;
};

UCLASS()
class OPENUIRUNTIME_API UOpenUIWorldProperties : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintPure, Category="OpenUI")
    static FString ReadString(const FOpenUIWorldNode& Node, const FString& Property);
    UFUNCTION(BlueprintPure, Category="OpenUI")
    static double ReadNumber(const FOpenUIWorldNode& Node, const FString& Property);
    UFUNCTION(BlueprintPure, Category="OpenUI")
    static TArray<double> ReadNumbers(const FOpenUIWorldNode& Node, const FString& Property);
    UFUNCTION(BlueprintPure, Category="OpenUI")
    static TArray<FString> ReadStrings(const FOpenUIWorldNode& Node, const FString& Property);
};

UCLASS(Blueprintable, BlueprintType)
class OPENUIRUNTIME_API UOpenUIWorldBinding : public UObject
{
    GENERATED_BODY()
public:
    UPROPERTY(BlueprintReadOnly, Category="OpenUI")
    TObjectPtr<UOpenUIWorldRenderer> Renderer;
    UFUNCTION(BlueprintNativeEvent, Category="OpenUI")
    void Bind(const FOpenUIWorldNode& Node);
    UFUNCTION(BlueprintNativeEvent, Category="OpenUI")
    void Update(const FOpenUIWorldNode& Node);
    UFUNCTION(BlueprintNativeEvent, Category="OpenUI")
    void Unbind();
    virtual void Bind_Implementation(const FOpenUIWorldNode& Node);
    virtual void Update_Implementation(const FOpenUIWorldNode& Node);
    virtual void Unbind_Implementation();

    virtual UWorld* GetWorld() const override;
    virtual void Step(float Seconds) {}
    virtual int32 BarCount() const { return 0; }
    virtual AActor* ActorAt(int32 Index) const { return nullptr; }
    AActor* BarAt(int32 Index) const { return ActorAt(Index); }
    virtual double TargetAt(int32 Index) const { return 0; }
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOpenUIWorldAction, const FString&, Action, const FString&, EventJson);

UCLASS(ClassGroup=OpenUI, meta=(BlueprintSpawnableComponent))
class OPENUIRUNTIME_API UOpenUIWorldRenderer : public UActorComponent
{
    GENERATED_BODY()
public:
    UOpenUIWorldRenderer();

    UFUNCTION(BlueprintCallable, Category="OpenUI")
    void RegisterBinding(FName Component, TSubclassOf<UOpenUIWorldBinding> BindingClass);
    UFUNCTION(BlueprintCallable, Category="OpenUI")
    void AttachView(UOpenUIView* InView);
    UFUNCTION(BlueprintCallable, Category="OpenUI")
    void RegisterAnchor(UOpenUIAnchorComponent* Anchor);
    UFUNCTION(BlueprintPure, Category="OpenUI")
    FVector ResolveAnchor(FName Name, int32 FallbackIndex = 0) const;
    UFUNCTION(BlueprintPure, Category="OpenUI")
    FOpenUIWorldNode GetNode(const FString& Key) const;
    UFUNCTION(BlueprintPure, Category="OpenUI")
    UOpenUIWorldBinding* FindBinding(const FString& Key) const;
    UPROPERTY(BlueprintAssignable, Category="OpenUI")
    FOpenUIWorldAction OnAction;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="OpenUI")
    FVector ChartPad = FVector::ZeroVector;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="OpenUI")
    float HeightScale = 1.f;
    UPROPERTY(BlueprintReadOnly, Category="OpenUI")
    FString Alert = TEXT("nominal");

    int32 BindingCount() const { return Bindings.Num(); }
    int32 BarCount() const;
    int32 CountType(FName Component) const;
    bool IsMobileAnchor(FName Name) const;
    int32 StoryFrame = 0;
    void Advance(float Seconds);
    void Illuminate(class UStaticMeshComponent* Mesh, FLinearColor Tint);
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
    UFUNCTION()
    void Route(const FString& Action, const FString& EventJson);
    void Reconcile(const TSharedPtr<FJsonValue>& Root);
    void FlushPending();
    void ApplySnapshot(const TSharedPtr<FJsonValue>& Root);
    TSharedPtr<FJsonValue> PendingRoot;
    bool bPendingSnapshot = false;
    bool bReconciling = false;

    UPROPERTY(Transient)
    TObjectPtr<UOpenUIView> View;
    UPROPERTY(Transient)
    TMap<FName, TSubclassOf<UOpenUIWorldBinding>> Registry;
    UPROPERTY(Transient)
    TMap<FString, TObjectPtr<UOpenUIWorldBinding>> Bindings;
    UPROPERTY(Transient)
    TObjectPtr<UMaterialInterface> Glow;
    UPROPERTY(Transient)
    TObjectPtr<UTexture2D> White;

    TWeakPtr<SOpenUIView> Slate;
    TMap<FName, TWeakObjectPtr<UOpenUIAnchorComponent>> Anchors;
    TMap<FString, FOpenUIWorldNode> Nodes;
    TMap<FString, TSharedPtr<FJsonValue>> Previous;
};
