#include "OpenUIView.h"
#include "OpenUIWidgets.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonSerializer.h"

TSharedRef<SOpenUIView> UOpenUIView::SlateView()
{
    if (!Native)
    {
        Native = SNew(SOpenUIView).LibraryJson(Library).OnHostEvent_UObject(this, &UOpenUIView::Receive);
    }
    return Native.ToSharedRef();
}

TSharedRef<SWidget> UOpenUIView::RebuildWidget()
{
    return SlateView();
}

void UOpenUIView::ReleaseSlateResources(bool bReleaseChildren)
{
    Super::ReleaseSlateResources(bReleaseChildren);
    Native.Reset();
    Received = 0;
}

void UOpenUIView::SetLibraryJson(const FString& Json)
{
    Library = Json;
    if (Native) Native->SetLibraryJson(Json);
    Received = 0;
    OnStreamState.Broadcast(0, false);
}

void UOpenUIView::ResetStream()
{
    SlateView()->Reset();
    Received = 0;
    OnStreamState.Broadcast(0, false);
}

void UOpenUIView::SetToolResult(const FString& Tool, const FString& Json)
{
    SlateView()->SetToolResult(Tool, Json);
}

void UOpenUIView::PushChunk(const TArray<uint8>& Bytes)
{
    PushBytes(Bytes);
}

void UOpenUIView::PushBytes(TConstArrayView<uint8> Bytes)
{
    Received += Bytes.Num();
    SlateView()->PushChunk(Bytes);
    OnStreamState.Broadcast(Received, false);
}

void UOpenUIView::EndStream()
{
    SlateView()->EndStream();
    OnStreamState.Broadcast(Received, true);
}

bool UOpenUIView::SetControlValue(const FString& NodeKey, const FString& Value)
{
    return SlateView()->SetControlValue(NodeKey, Value);
}

void UOpenUIView::Receive(const FString& Kind, const TSharedPtr<FJsonObject>& Event)
{
    if (!Event) return;
    if (Kind == TEXT("continue_conversation"))
    {
        OnToAssistant.Broadcast(OpenUIWidgets::String(Event, TEXT("humanFriendlyMessage")));
    }
    else if (Kind == TEXT("open_url"))
    {
        const auto Params = OpenUIWidgets::Object(Event->TryGetField(TEXT("params")));
        OnOpenUrl.Broadcast(OpenUIWidgets::String(Params, TEXT("url")));
    }
    else
    {
        FString Json;
        if (FJsonSerializer::Serialize(Event.ToSharedRef(), TJsonWriterFactory<>::Create(&Json)))
        {
            OnCustomAction.Broadcast(Kind, Json);
        }
    }
}

bool UOpenUIStreamPlayer::Load(UOpenUIView* View, const FString& StreamFile, int32 BytesPerTick)
{
    Target = nullptr;
    Position = TotalBytes = 0;
    if (!View || BytesPerTick < 1 || !FFileHelper::LoadFileToArray(Recording,
        *FPaths::Combine(FPaths::ProjectContentDir(), StreamFile)) || Recording.IsEmpty()) return false;
    Target = View;
    Target->ResetStream();
    TotalBytes = Recording.Num();
    Step = BytesPerTick;
    return true;
}

bool UOpenUIStreamPlayer::Advance()
{
    if (!Target || Position >= TotalBytes) return false;
    const int32 Count = FMath::Min(Step, TotalBytes - Position);
    Target->PushBytes(MakeArrayView(Recording.GetData() + Position, Count));
    Position += Count;
    if (Position == TotalBytes) Target->EndStream();
    return Position < TotalBytes;
}

UOpenUIStreamPlayer* UOpenUIBlueprintLibrary::PlayRecording(UOpenUIView* View,
    const FString& LibraryFile, const FString& StreamFile, int32 BytesPerTick)
{
    FString Json;
    if (!View || !FFileHelper::LoadFileToString(Json, *FPaths::Combine(FPaths::ProjectContentDir(), LibraryFile)))
        return nullptr;
    View->SetLibraryJson(Json);
    UOpenUIStreamPlayer* Player = NewObject<UOpenUIStreamPlayer>(View);
    return Player->Load(View, StreamFile, BytesPerTick) ? Player : nullptr;
}
