#pragma once

#include "CoreMinimal.h"
#include "OpenUIView.h"
#include "OpenUIWorldRenderer.h"
#include "OpenUIWorldTestHost.generated.h"

// Exercise the same registration and delegate paths available to a host game.
UCLASS()
class UOpenUIWorldTestHost : public UOpenUIWorldBinding
{
    GENERATED_BODY()
public:
    int32 Updates = 0;
    bool bBound = false;
    bool bRegistrationDeferred = false;
    bool bMoving = false;
    FString Message;

    UPROPERTY(Transient)
    TObjectPtr<UOpenUIView> Panel;

    virtual void Bind_Implementation(const FOpenUIWorldNode& Node) override { bBound = true; }
    virtual void Update_Implementation(const FOpenUIWorldNode& Node) override
    {
        ++Updates;
        if (Node.Component == TEXT("Button") && Updates == 1)
        {
            // The title was visited before this button in the recorded answer.
            Renderer->RegisterBinding(TEXT("CardHeader"), UOpenUIWorldTestHost::StaticClass());
            bRegistrationDeferred = Renderer->FindBinding(TEXT("title")) == nullptr;
        }
    }
    virtual void Unbind_Implementation() override { bBound = false; }

    UFUNCTION()
    void HandleAction(const FString& Action, const FString& EventJson)
    {
        if (Action != TEXT("Dispatch") || !EventJson.Contains(TEXT("D4"))) return;
        bMoving = true;
        Panel->SetToolResult(TEXT("telemetry"), TEXT("{\"distance\":145,\"severity\":\"critical\"}"));
    }

    UFUNCTION()
    void HandleReport(const FString& Text) { Message = Text; }
};
