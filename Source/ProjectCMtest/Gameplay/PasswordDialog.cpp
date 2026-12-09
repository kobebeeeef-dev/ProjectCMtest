#include "Gameplay/PasswordDialog.h"

#include "Framework/Application/SlateApplication.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

void SPasswordDialog::Construct(const FArguments& InArgs)
{
	OnSubmitted = InArgs._OnSubmitted;
	OnCanceled = InArgs._OnCanceled;

	const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");

	ChildSlot
	[
		// Dims the whole game view behind the dialog.
		SNew(SBorder)
		.BorderImage(White)
		.BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.45f))
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(SBorder)
			.BorderImage(White)
			.BorderBackgroundColor(FLinearColor(0.06f, 0.06f, 0.08f, 0.95f))
			.Padding(FMargin(32.f, 24.f))
			[
				SNew(SVerticalBox)

				+ SVerticalBox::Slot()
				.AutoHeight()
				.HAlign(HAlign_Center)
				.Padding(0.f, 0.f, 0.f, 16.f)
				[
					SNew(STextBlock)
					.Text(InArgs._Prompt)
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", 24))
					.ColorAndOpacity(FLinearColor::White)
				]

				+ SVerticalBox::Slot()
				.AutoHeight()
				.HAlign(HAlign_Center)
				[
					SNew(SBox)
					.WidthOverride(240.f)
					[
						SAssignNew(TextBox, SEditableTextBox)
						.Font(FCoreStyle::GetDefaultFontStyle("Regular", 18))
						.SelectAllTextWhenFocused(true)
						.ClearKeyboardFocusOnCommit(false)
						.OnKeyDownHandler(this, &SPasswordDialog::OnTextBoxKeyDown)
						.OnTextCommitted_Lambda([this](const FText&, ETextCommit::Type CommitType)
						{
							if (CommitType == ETextCommit::OnEnter)
							{
								Submit();
							}
						})
					]
				]

				+ SVerticalBox::Slot()
				.AutoHeight()
				.HAlign(HAlign_Center)
				.Padding(0.f, 8.f, 0.f, 0.f)
				[
					SAssignNew(ErrorText, STextBlock)
					.Text(FText::FromString(TEXT("Wrong password")))
					.Font(FCoreStyle::GetDefaultFontStyle("Regular", 14))
					.ColorAndOpacity(FLinearColor(1.f, 0.35f, 0.3f))
					.Visibility(EVisibility::Hidden)
				]

				+ SVerticalBox::Slot()
				.AutoHeight()
				.HAlign(HAlign_Center)
				.Padding(0.f, 12.f, 0.f, 0.f)
				[
					SNew(SHorizontalBox)

					+ SHorizontalBox::Slot()
					.AutoWidth()
					.Padding(0.f, 0.f, 12.f, 0.f)
					[
						SNew(SButton)
						.Text(FText::FromString(TEXT("OK")))
						.OnClicked_Lambda([this]() { Submit(); return FReply::Handled(); })
					]

					+ SHorizontalBox::Slot()
					.AutoWidth()
					[
						SNew(SButton)
						.Text(FText::FromString(TEXT("Cancel")))
						.OnClicked_Lambda([this]() { Cancel(); return FReply::Handled(); })
					]
				]
			]
		]
	];
}

void SPasswordDialog::ResetAndFocus()
{
	if (TextBox.IsValid())
	{
		TextBox->SetText(FText::GetEmpty());
		FSlateApplication::Get().SetAllUserFocus(TextBox, EFocusCause::SetDirectly);
	}
}

void SPasswordDialog::Submit()
{
	const FString Entered = TextBox.IsValid() ? TextBox->GetText().ToString() : FString();
	if (OnSubmitted.IsBound() && OnSubmitted.Execute(Entered))
	{
		// Right: the owner has closed the dialog.
		return;
	}

	// Wrong: say so, and let the player try again.
	if (ErrorText.IsValid())
	{
		ErrorText->SetVisibility(EVisibility::Visible);
	}
	ResetAndFocus();
}

void SPasswordDialog::Cancel()
{
	OnCanceled.ExecuteIfBound();
}

FReply SPasswordDialog::OnTextBoxKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	// Escape closes the dialog. Handling it here also keeps it from stopping Play In Editor.
	if (InKeyEvent.GetKey() == EKeys::Escape)
	{
		Cancel();
		return FReply::Handled();
	}
	return FReply::Unhandled();
}

FReply SPasswordDialog::OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	return OnTextBoxKeyDown(MyGeometry, InKeyEvent);
}
