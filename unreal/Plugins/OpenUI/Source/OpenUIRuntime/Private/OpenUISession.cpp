#include "OpenUISession.h"
#include "Containers/StringConv.h"

THIRD_PARTY_INCLUDES_START
#include <openui/openui.h>
THIRD_PARTY_INCLUDES_END

FOpenUISession::FOpenUISession(const FString& Library)
{
    FTCHARToUTF8 Utf8(*Library);
    Handle = oui_session_create(Utf8.Get(), Utf8.Length());
}

FOpenUISession::~FOpenUISession()
{
    if (Handle) oui_session_destroy(Handle);
}

void FOpenUISession::Push(TConstArrayView<uint8> Bytes)
{
    if (Handle && Bytes.Num()) oui_session_push(Handle, reinterpret_cast<const char*>(Bytes.GetData()), Bytes.Num());
}

void FOpenUISession::SetToolResult(const FString& Tool, const FString& Json)
{
    FTCHARToUTF8 Data(*Json);
    if (Handle) oui_session_set_tool_result(Handle, TCHAR_TO_UTF8(*Tool), Data.Get(), Data.Length());
}

void FOpenUISession::End()
{
    if (Handle) oui_session_end(Handle);
}

void FOpenUISession::Reset()
{
    if (Handle) oui_session_reset(Handle);
}

void FOpenUISession::Click(const FString& Key)
{
    if (Handle) oui_session_click(Handle, TCHAR_TO_UTF8(*Key));
}

void FOpenUISession::Type(const FString& Key, const FString& Value)
{
    FTCHARToUTF8 Utf8(*Value);
    if (Handle) oui_session_type(Handle, TCHAR_TO_UTF8(*Key), Utf8.Get(), Utf8.Length());
}

uint64 FOpenUISession::Revision() const
{
    return Handle ? oui_session_revision(Handle) : 0;
}

FString FOpenUISession::Snapshot() const
{
    return Handle ? FString(UTF8_TO_TCHAR(oui_session_snapshot_json(Handle, nullptr))) : TEXT("{}");
}

FString FOpenUISession::Patches()
{
    return Handle ? FString(UTF8_TO_TCHAR(oui_session_patches_json(Handle, nullptr))) : TEXT("[]");
}

FString FOpenUISession::Events()
{
    return Handle ? FString(UTF8_TO_TCHAR(oui_session_drain_events_json(Handle, nullptr))) : TEXT("[]");
}
