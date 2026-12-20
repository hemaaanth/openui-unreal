#include "Modules/ModuleManager.h"
#include "Framework/Docking/TabManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "SOpenUIView.h"
#include "Widgets/Docking/SDockTab.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

class SOpenUIPreview final : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SOpenUIPreview) {}
    SLATE_END_ARGS()
    void Construct(const FArguments&)
    {
        const FString Dir = FPaths::Combine(FPaths::ProjectContentDir(), TEXT("Data"));
        FString Library;
        if (!FFileHelper::LoadFileToString(Library, *FPaths::Combine(Dir, TEXT("demo-library.json"))) ||
            !FFileHelper::LoadFileToArray(Recording, *FPaths::Combine(Dir, TEXT("streams/hero.oui"))))
        {
            ChildSlot [SNew(STextBlock).Text(FText::FromString(TEXT("Add demo-library.json and streams/hero.oui to Content/Data.")))];
            return;
        }
        ChildSlot
        [
            SNew(SVerticalBox)
            + SVerticalBox::Slot().AutoHeight()
            [ SNew(SButton).Text(FText::FromString(TEXT("Replay recorded stream"))).OnClicked(this, &SOpenUIPreview::Replay) ]
            + SVerticalBox::Slot().FillHeight(1)
            [ SAssignNew(View, SOpenUIView).LibraryJson(Library) ]
        ];
        Replay();
    }
private:
    FReply Replay()
    {
        View->Reset();
        Offset = 0;
        if (!bPlaying)
        {
            bPlaying = true;
            RegisterActiveTimer(1.f / 30, FWidgetActiveTimerDelegate::CreateSP(this, &SOpenUIPreview::Step));
        }
        return FReply::Handled();
    }
    EActiveTimerReturnType Step(double, float)
    {
        const int32 Count = FMath::Min(8, Recording.Num() - Offset);
        View->PushChunk(MakeArrayView(Recording.GetData() + Offset, Count));
        Offset += Count;
        if (Offset < Recording.Num()) return EActiveTimerReturnType::Continue;
        View->EndStream();
        bPlaying = false;
        return EActiveTimerReturnType::Stop;
    }
    TArray<uint8> Recording;
    TSharedPtr<SOpenUIView> View;
    int32 Offset = 0;
    bool bPlaying = false;
};

class FOpenUIEditorModule final : public IModuleInterface
{
public:
    void StartupModule() override
    {
        FGlobalTabmanager::Get()->RegisterNomadTabSpawner(TEXT("OpenUIPreview"),
            FOnSpawnTab::CreateLambda([](const FSpawnTabArgs&)
            {
                return SNew(SDockTab).TabRole(ETabRole::NomadTab)[SNew(SOpenUIPreview)];
            })).SetDisplayName(FText::FromString(TEXT("OpenUI Preview")));
    }
    void ShutdownModule() override
    {
        FGlobalTabmanager::Get()->UnregisterNomadTabSpawner(TEXT("OpenUIPreview"));
    }
};

IMPLEMENT_MODULE(FOpenUIEditorModule, OpenUIEditor)
