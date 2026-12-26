// Copyright Lewis Scrivens. All Rights Reserved.

#include "Slate/SImGuiViewportWidget.h"

#include <Engine/Engine.h>
#include <Engine/GameViewportClient.h>
#include <Framework/Commands/InputBindingManager.h>
#include <GameFramework/InputSettings.h>
#include <GameFramework/PlayerController.h>

#include "TBImGuiTypes.h"
#include "TBImGuiUtils.h"

void SImGuiViewportWidget::Construct(const FArguments& InArgs)
{
	checkf(IsValid(InArgs._GameInstance), TEXT("Trying to construct ImGui viewport widget with invalid context!"));
	GameInstanceWeak = InArgs._GameInstance;
	
	SImGuiWidget::FArguments ParentArgs;
	ParentArgs._IsOwnedByApp = InArgs._IsOwnedByApp;
	ParentArgs._Context = InArgs._Context;
	
	SImGuiWidget::Construct(ParentArgs);
}

void SImGuiViewportWidget::SetInputPassthrough(bool bPassthrough)
{
	bInputPassthrough = bPassthrough;
}

void SImGuiViewportWidget::SetDisableInputPassthrough(bool bDisablePassthrough)
{
	if (bDisablePassthrough && DisableInputPassthroughCount >= TNumericLimits<uint16>::Max() ||
		!bDisablePassthrough && DisableInputPassthroughCount <= 0)
	{
		return;
	}
	
	bDisablePassthrough ? DisableInputPassthroughCount++ : DisableInputPassthroughCount--;
}

bool SImGuiViewportWidget::CanInputPassthrough() const
{
	return DisableInputPassthroughCount == 0 && bInputPassthrough;
}

FReply SImGuiViewportWidget::OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& Event)
{
	SImGuiWidget::OnMouseMove(MyGeometry, Event);
	
	FTBImGuiContextScope ContextScope(OwningContext);
	ImGuiIO& IO = ImGui::GetIO();
	return !IO.WantCaptureMouse && CanInputPassthrough() ? FReply::Unhandled() : FReply::Handled();
}

FReply SImGuiViewportWidget::OnKeyChar(const FGeometry& MyGeometry, const FCharacterEvent& Event)
{
	const FReply Reply = SImGuiWidget::OnKeyChar(MyGeometry, Event);
	
	FTBImGuiContextScope ContextScope(OwningContext);
	return (!CanInputPassthrough() || ImGui::GetIO().WantCaptureKeyboard) ? FReply::Handled() : Reply;
}

FReply SImGuiViewportWidget::OnMouseWheel(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	FTBImGuiContextScope ContextScope(OwningContext);
	
	ImGuiIO& IO = ImGui::GetIO();
	if (!IO.WantCaptureMouse && CanInputPassthrough())
	{
		return FReply::Unhandled();
	}
	
	return SImGuiWidget::OnMouseWheel(MyGeometry, MouseEvent);
}

FReply SImGuiViewportWidget::OnFocusReceived(const FGeometry& MyGeometry, const FFocusEvent& InFocusEvent)
{
	// Flush any pressed keys to avoid them getting stuck on in the game input state.
	FTBImGuiUtils::FlushGameInput(GameInstanceWeak.Get());
	return SImGuiWidget::OnFocusReceived(MyGeometry, InFocusEvent);
}

FReply SImGuiViewportWidget::HandleKeyEvent(const FKeyEvent& InEvent, bool bKeyDown)
{
	FTBImGuiContextScope ContextScope(OwningContext);
	
	// Only process passthrough for keyboard input.
	// Otherwise, gamepad navigation will be passed through the viewport and remain unprocessed.
	if (!InEvent.GetKey().IsGamepadKey())
	{
		ImGuiIO& IO = ImGui::GetIO();
		if (!IO.WantCaptureKeyboard && CanInputPassthrough())
		{
			return FReply::Unhandled();
		}
	}
	
	return SImGuiWidget::HandleKeyEvent(InEvent, bKeyDown);
}

FReply SImGuiViewportWidget::HandleMouseButtonEvent(const FPointerEvent& InEvent, const ETBMouseButtonEvent InMouseButtonEvent)
{
	FTBImGuiContextScope ContextScope(OwningContext);
	
	ImGuiIO& IO = ImGui::GetIO();
	if (!IO.WantCaptureMouse && CanInputPassthrough())
	{
		return FReply::Unhandled();
	}
	
	return SImGuiWidget::HandleMouseButtonEvent(InEvent, InMouseButtonEvent);
}

bool SImGuiViewportWidget::ShouldHandleKeyEvent(const FKeyEvent& InEvent) const
{
	if (!SImGuiWidget::ShouldHandleKeyEvent(InEvent))
	{
		return false;
	}
	
	// If our game viewport does not have user focus, allow all key events.
	{
		bool bAppHasFocus;
		if (GEngine && IsValid(GEngine->GameViewport) && GEngine->GameViewport->Viewport)
		{
			bAppHasFocus = GEngine->GameViewport->Viewport->IsForegroundWindow();
		}
		else
		{
			bAppHasFocus = FApp::HasFocus();
		}
		
		if (!bAppHasFocus)
		{
			return true;
		}
	}
	
	// If it's the end PIE session key, do not handle it.
	TSharedPtr<FUICommandInfo> StopPieCommand = FInputBindingManager::Get().FindCommandInContext("PlayWorld", "StopPlaySession");
	if (StopPieCommand.IsValid())
	{
		const FInputChord InputChord = FInputChord(InEvent.GetKey(), InEvent.IsShiftDown(), InEvent.IsControlDown(), InEvent.IsAltDown(), InEvent.IsCommandDown());
		if (StopPieCommand->HasActiveChord(InputChord))
		{
			return false;
		}
	}

	const bool bControlPressed = InEvent.IsControlDown();
	const bool bShiftPressed = InEvent.IsShiftDown();
	const bool bAltPressed = InEvent.IsAltDown();
	const bool bCmdPressed = InEvent.IsCommandDown();
	
	// If it's bound to open the console, do not handle it.
	if (!bControlPressed && !bShiftPressed && !bAltPressed && !bCmdPressed)
	{
		const UInputSettings* const InputSettings = GetDefault<UInputSettings>();
		if (IsValid(InputSettings) && InputSettings->ConsoleKeys.Contains(InEvent.GetKey()))
		{
			return false;
		}
	}
	
	// If it's bound to any existing commands for this viewports player controller, do not handle it.
	// Modifier keys are always handled, as the engine binds a command to both shift keys by default.
	if (GameInstanceWeak.IsValid() && !InEvent.GetKey().IsModifierKey())
	{
		APlayerController* const LocalPlayerController = GameInstanceWeak->GetFirstLocalPlayerController();
		if (IsValid(LocalPlayerController) && IsValid(LocalPlayerController->PlayerInput))
		{
			for (const FKeyBind& KeyBind : LocalPlayerController->PlayerInput->DebugExecBindings)
			{
				// Taken from UPlayerInput::GetBind
				const FKey Key = InEvent.GetKey();
				if (KeyBind.Key == Key && !KeyBind.bDisabled)
				{
					if ((!KeyBind.Control || bControlPressed) && (!KeyBind.Shift || bShiftPressed) && (!KeyBind.Alt || bAltPressed) && (!KeyBind.Cmd || bCmdPressed)
						&&	(!KeyBind.bIgnoreCtrl || !bControlPressed) && (!KeyBind.bIgnoreShift || !bShiftPressed) && (!KeyBind.bIgnoreAlt || !bAltPressed) && (!KeyBind.bIgnoreCmd || !bCmdPressed))
					{
						return false;
					}
				}
			}
		}
	}
	
	return true;
}

FVector2D SImGuiViewportWidget::ComputeDesiredSize(float LayoutScaleMultiplier) const
{
	// Returning zero so content is auto-scaled to the viewport.
	return FVector2D::ZeroVector;
}
