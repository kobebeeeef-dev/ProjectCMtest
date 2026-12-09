#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class SEditableTextBox;
class STextBlock;

/** Returns true if the password was right (the dialog is then closed by the owner). */
DECLARE_DELEGATE_RetVal_OneParam(bool, FOnPasswordSubmitted, const FString& /*Text*/);
DECLARE_DELEGATE(FOnPasswordCanceled);

/**
 * Small modal dialog drawn over the game view: a prompt ("Password?") and a short text field below it,
 * with OK and Cancel buttons. Enter = OK, Escape = Cancel. A wrong entry shows "Wrong password" and clears the field.
 * Built in C++ (Slate), so it needs no widget asset. APasswordGimmick opens and closes it.
 */
class PROJECTCMTEST_API SPasswordDialog : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SPasswordDialog)
		: _Prompt(FText::FromString(TEXT("Password?")))
	{}
		SLATE_ARGUMENT(FText, Prompt)
		SLATE_EVENT(FOnPasswordSubmitted, OnSubmitted)
		SLATE_EVENT(FOnPasswordCanceled, OnCanceled)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	/** Empties the field and gives it keyboard focus. */
	void ResetAndFocus();

	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;

private:
	void Submit();
	void Cancel();
	FReply OnTextBoxKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent);

	TSharedPtr<SEditableTextBox> TextBox;
	TSharedPtr<STextBlock> ErrorText;
	FOnPasswordSubmitted OnSubmitted;
	FOnPasswordCanceled OnCanceled;
};
