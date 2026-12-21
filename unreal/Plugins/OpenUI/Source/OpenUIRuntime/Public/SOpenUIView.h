#pragma once

#include "CoreMinimal.h"
#include "Dom/JsonObject.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"

class SBox;
class SScrollBox;
class STextBlock;
class FOpenUISession;

class OPENUIRUNTIME_API SOpenUIComponent : public SCompoundWidget
{
public:
    FString NodeKey;
    FString ComponentType;
    TSharedPtr<FJsonObject> Props;
    TSharedPtr<SWidget> FocusTarget;
    TFunction<void()> Click;
    TFunction<void(const FString&)> Edit;

    // Scripted controls use the same commit handler as their Slate input.
    virtual bool SetControlValue(const FString&) { return false; }

    virtual bool StepControl(int32) { return false; }
    virtual bool HasControlFocus() const { return FocusTarget && FocusTarget->HasKeyboardFocus(); }

    // Called after all children in this batch have their new props.
    virtual void Apply(const TArray<TSharedPtr<SOpenUIComponent>>& Items,
                       const TOptional<FString>& BoundValue) = 0;
};

using FOpenUIFactory = TFunction<TSharedRef<SOpenUIComponent>(const FString&)>;
using FOpenUIRegistry = TMap<FString, FOpenUIFactory>;
DECLARE_DELEGATE_TwoParams(FOpenUIEvent, const FString&, const TSharedPtr<FJsonObject>&)

class OPENUIRUNTIME_API SOpenUIView : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SOpenUIView) {}
        SLATE_ARGUMENT(FString, LibraryJson)
        SLATE_ARGUMENT(FOpenUIRegistry, Components)
        SLATE_EVENT(FOpenUIEvent, OnHostEvent)
    SLATE_END_ARGS()

    void Construct(const FArguments& Args);
    // UMG hosts can install project factories before the first chunk.
    void RegisterComponent(const FString& Type, FOpenUIFactory Factory) { Registry.Add(Type, MoveTemp(Factory)); }
    void SetLibraryJson(const FString& LibraryJson);
    void SetToolResult(const FString& Tool, const FString& Json);
    void PushChunk(TConstArrayView<uint8> Bytes);
    void EndStream();
    DECLARE_MULTICAST_DELEGATE_OneParam(FSnapshotChanged, const TSharedPtr<FJsonValue>&)
    FSnapshotChanged OnSnapshot;
    TSharedPtr<FJsonValue> GetSnapshotRoot() const { return SnapshotRoot; }
    void Reset();
    TSharedPtr<SOpenUIComponent> FindNode(const FString& NodeKey) const;
    bool SetControlValue(const FString& NodeKey, const FString& Value);
    bool FocusNode(const FString& NodeKey, bool bReveal = true);
    FString FocusedKey() const;
    float ScrollOffset() const;
    TSharedRef<SScrollBox> GetScroller() const { return Scroller.ToSharedRef(); }
    FString VisibleWarning() const;
    float ScrollLimit() const;
    void ScrollTo(float Offset);
    virtual bool SupportsKeyboardFocus() const override { return true; }
    virtual FReply OnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

private:
    void UpdateTree();
    void ApplyBranch(const FString& NodeKey, TSet<FString>& Seen, const TSharedPtr<FJsonObject>& State);
    void DeliverEvents();
    void ClearTree();

    TSharedPtr<FOpenUISession> Session;
    TSharedPtr<SScrollBox> Scroller;
    TSharedPtr<SBox> Mount;
    TSharedPtr<STextBlock> WarningText;
    FOpenUIRegistry Registry;
    FOpenUIEvent HostEvent;
    TMap<FString, TSharedPtr<SOpenUIComponent>> Nodes;
    TArray<FString> FocusOrder;
    TSet<FString> Dirty;
    TSharedPtr<FJsonValue> SnapshotRoot;
    FString RootKey;
    TWeakPtr<SOpenUIComponent> Mounted;
    uint64 Revision = 0;
};
