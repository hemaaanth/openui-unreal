#pragma once

#include "CoreMinimal.h"

struct oui_session;

// Keep all C ABI calls and borrowed buffers on this side of the adapter.
class FOpenUISession
{
public:
    explicit FOpenUISession(const FString& Library);
    ~FOpenUISession();
    FOpenUISession(const FOpenUISession&) = delete;
    FOpenUISession& operator=(const FOpenUISession&) = delete;
    void SetToolResult(const FString& Tool, const FString& Json);
    void Push(TConstArrayView<uint8> Bytes);
    void End();
    void Reset();
    void Click(const FString& Key);
    void Type(const FString& Key, const FString& Value);
    uint64 Revision() const;
    FString Snapshot() const;
    FString Patches();
    FString Events();
private:
    oui_session* Handle;
};
