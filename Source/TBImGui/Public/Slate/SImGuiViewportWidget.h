// Copyright Lewis Scrivens. All Rights Reserved.

#pragma once

#include "SImGuiWidget.h"

#include <Engine/GameInstance.h>

/// @brief ImGui widget overlay for a runtime game viewport.
class TBIMGUI_API SImGuiViewportWidget : public SImGuiWidget
{
public:
	
	SLATE_BEGIN_ARGS(SImGuiViewportWidget)
		: _IsOwnedByApp(true)
		, _Context(nullptr)
		, _GameInstance(nullptr)
		{}
		SLATE_ARGUMENT(bool, IsOwnedByApp);
		SLATE_ARGUMENT(TSharedPtr<FTBImGuiContext>, Context);
		SLATE_ARGUMENT(TObjectPtr<UGameInstance>, GameInstance);
	SLATE_END_ARGS()
	
	void Construct(const FArguments& InArgs);
	
	/// Begin SImGuiOverlay Override
	virtual FReply OnKeyChar(const FGeometry& MyGeometry, const FCharacterEvent& Event) override;
	virtual FReply OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseWheel(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply OnFocusReceived(const FGeometry& MyGeometry, const FFocusEvent& InFocusEvent) override;
	/// Begin SImGuiOverlay Override
	
	/// @brief Set the input passthrough state for this widget.
	/// @note If true, mouse/keyboard input will be marked unhandled and passed through the widget to the game viewport.
	/// @note If false, mouse/keyboard input will always be caught by the viewport overlay if input is enabled.
	void SetInputPassthrough(bool bPassthrough);

	/// @brief Disable all input passthrough.
	/// @note Can be useful for temporarily disabling passthrough.
	void SetDisableInputPassthrough(bool bDisablePassthrough);
	
	/// @brief Is the input pass through this widget?
	bool CanInputPassthrough() const;
	
protected:
	
	/// Begin SImGuiOverlay Override
	virtual FReply HandleKeyEvent(const FKeyEvent& InEvent, bool bKeyDown) override;
	virtual FReply HandleMouseButtonEvent(const FPointerEvent& InEvent, const ETBMouseButtonEvent InMouseButtonEvent) override;
	virtual bool ShouldHandleKeyEvent(const FKeyEvent& InEvent) const override;
	/// End SImGuiOverlay Override
	
private:
	
	/// Begin SImGuiOverlay Override
	virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override;
	/// End SImGuiOverlay Override
	
	TWeakObjectPtr<UGameInstance> GameInstanceWeak = nullptr;
	
	bool bInputPassthrough = true;
	uint16 DisableInputPassthroughCount = 0;
};
