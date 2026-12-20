#pragma once

#include "SOpenUIView.h"
#include "Styling/CoreStyle.h"

namespace OpenUIWidgets
{
    using FObject = TSharedPtr<FJsonObject>;
    using FValue = TSharedPtr<FJsonValue>;
    using FValues = TArray<FValue>;
    using FItems = TArray<TSharedPtr<SOpenUIComponent>>;

    inline FString String(const FObject& Obj, const TCHAR* Field)
    {
        FString Result;
        if (Obj) Obj->TryGetStringField(Field, Result);
        return Result;
    }

    inline FObject Object(const FValue& Value)
    {
        const FObject* Result = nullptr;
        return Value && Value->TryGetObject(Result) ? *Result : nullptr;
    }

    inline const FValues& Array(const FObject& Obj, const TCHAR* Field)
    {
        static const FValues Empty;
        const FValues* Result = nullptr;
        return Obj && Obj->TryGetArrayField(Field, Result) ? *Result : Empty;
    }

    inline FSlateFontInfo Font(float Points, bool bBold = false)
    {
        return FCoreStyle::GetDefaultFontStyle(bBold ? TEXT("Bold") : TEXT("Regular"), Points);
    }

    inline const FSlateBrush* WhiteBrush() { return FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")); }
    inline const FLinearColor Night(0.009f, 0.017f, 0.034f);
    inline const FLinearColor Panel(0.022f, 0.042f, 0.075f);
    inline const FLinearColor Ink(0.90f, 0.95f, 1.0f);
    inline const FLinearColor Muted(0.46f, 0.65f, 0.80f);
    inline const FLinearColor Mint(0.12f, 0.94f, 0.73f);
    inline const FLinearColor Gold(1.0f, 0.66f, 0.17f);

    FOpenUIRegistry Builtins();
    TSharedRef<SOpenUIComponent> Placeholder(const FString& Name);
}
