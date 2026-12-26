// Copyright Lewis Scrivens. All Rights Reserved.

#include "TBImGuiUtils.h"

#include <Engine/Engine.h>
#include <Engine/World.h>
#include <Engine/Texture2D.h>
#include <Engine/StaticMesh.h>
#include <Engine/GameViewportClient.h>
#include <Engine/LocalPlayer.h>
#include <Engine/TextureRenderTarget2D.h>
#include <Widgets/SWidget.h>
#include <Widgets/SWindow.h>
#include <CanvasItem.h>
#include <CanvasTypes.h>
#include <StaticMeshResources.h>
#include <TextureResource.h>
#include <SceneView.h>
#include <HAL/PlatformFileManager.h>
#include <Interfaces/IPluginManager.h>

THIRD_PARTY_INCLUDES_START
#include <imgui.h>
#include <imgui_internal.h>
#if WITH_NETIMGUI
#include <NetImgui_Api.h>
#endif
#if WITH_IMGUIZMO
#include <ImGuizmo.h>
#endif
THIRD_PARTY_INCLUDES_END

#include "TBImGuiTypes.h"
#include "TBImGuiContext.h"
#include "TBImGuiSubsystem.h"
#include "Slate/SImGuiViewportWidget.h"

static TOptional<FPluginDescriptor> CachedDescriptor;

void CachePluginDescriptor()
{
	TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT("TBImGui"));
	if (Plugin.IsValid())
	{
		CachedDescriptor = Plugin->GetDescriptor();
	}
}

int32 FTBImGuiUtils::GetSessionId()
{
#if WITH_EDITOR
	return UE::GetPlayInEditorID();
#else
	return 0;
#endif
}

FString FTBImGuiUtils::GetConfigDir()
{
	return FPaths::GeneratedConfigDir() / FPlatformProperties::PlatformName();
}

FString FTBImGuiUtils::GetImGuiConfigPath(const FString& InContextName)
{
	// Prefixed because Unreal saves its own Game.ini in this directory.
	return GetConfigDir() / FString::Printf(TEXT("ImGui_%s.ini"), *InContextName);
}

FString FTBImGuiUtils::GetImGuiLogPath(const FString& InContextName)
{
	return FPaths::ProjectLogDir() / InContextName + TEXT(".log");
}

int32 FTBImGuiUtils::GetPluginVersion()
{
	if (!CachedDescriptor.IsSet())
	{
		CachePluginDescriptor();
	}
	
	return CachedDescriptor.GetValue().Version;
}

FString FTBImGuiUtils::GetPluginVersionName()
{
	if (!CachedDescriptor.IsSet())
	{
		CachePluginDescriptor();
	}
	
	return CachedDescriptor.GetValue().VersionName;
}

TArray<FString> FTBImGuiUtils::GetEngineFontPaths()
{
	TArray<FString> FontPaths;
	IPlatformFile& PlatformFile = FPlatformFileManager::Get().GetPlatformFile();
	FString FontsDirectory = FPaths::EngineContentDir() / TEXT("Slate/Fonts");
	if (PlatformFile.DirectoryExists(*FontsDirectory))
	{
		TArray<FString> FoundPaths;
		PlatformFile.FindFiles(FoundPaths, *FontsDirectory, TEXT(".ttf"));
		for (const FString& Path : FoundPaths)
		{
			if (FPaths::FileExists(Path))
			{
				FontPaths.Add(Path);
			}
		}
	}
	
	return FontPaths;
}

bool FTBImGuiUtils::CopyStringToFixedUtf8(UTF8CHAR* InDest, const int32 InDestSize, const FString& InString)
{
	if (InDestSize <= 0)
	{
		return false;
	}
	
	const FTCHARToUTF8 Converter(*InString);
	const int32 RequiredBytes = Converter.Length();
	const int32 BytesToCopy = FMath::Min(RequiredBytes, InDestSize - 1);
	FMemory::Memcpy(InDest, Converter.Get(), BytesToCopy);
	InDest[BytesToCopy] = '\0';

	return RequiredBytes + 1 <= InDestSize;
}

UTexture2D* FTBImGuiUtils::CreateColoredTexture(const FColor& InColor, const int32 InSizeX, const int32 InSizeY)
{
	UTexture2D* const Texture = UTexture2D::CreateTransient(InSizeX, InSizeY);
	if (ensureMsgf(IsValid(Texture), TEXT("Failed to create texture!")))
	{
		Texture->SRGB = true;

		FTexture2DMipMap& Mip = Texture->GetPlatformData()->Mips[0];
		void* const Data = Mip.BulkData.Lock(LOCK_READ_WRITE);
		FColor* Pixels = static_cast<FColor*>(Data);
		const int32 NumPixels = InSizeX * InSizeY;
		for (int32 i = 0; i < NumPixels; ++i)
		{
			Pixels[i] = InColor;
		}
		
		Mip.BulkData.Unlock();
		Texture->UpdateResource();
		return Texture;
	}
	
	return nullptr;
}

UWorld* FTBImGuiUtils::GetWorld()
{
	check(IsValid(GEngine));

#if WITH_EDITOR
	const int32 PieId = UE::GetPlayInEditorID();
	if (PieId != INDEX_NONE)
	{
		if (const FWorldContext* const PieContext = GEngine->GetWorldContextFromPIEInstance(PieId))
		{
			if (UWorld* const PieWorld = GetValid(PieContext->World()))
			{
				return PieWorld;
			}
		}
	}
#endif

	UWorld* PieFallbackWorld = nullptr;
	for (const FWorldContext& Context : GEngine->GetWorldContexts())
	{
		UWorld* const ContextWorld = GetValid(Context.World());
		if (!ContextWorld)
		{
			continue;
		}
		
		if (Context.WorldType == EWorldType::Game || Context.WorldType == EWorldType::GameRPC)
		{
			return ContextWorld;
		}

#if WITH_EDITOR
		// Accept PIE contexts too. 
		// Prefer the primary instance so multi-client PIE resolves deterministically.
		if (Context.WorldType == EWorldType::PIE && (Context.bIsPrimaryPIEInstance || !PieFallbackWorld))
		{
			PieFallbackWorld = ContextWorld;
		}
#endif
	}

	if (IsValid(PieFallbackWorld))
	{
		return PieFallbackWorld;
	}

	if (UGameViewportClient* const GameViewport = GetValid(GEngine->GameViewport))
	{
		return GameViewport->GetWorld();
	}

	return nullptr;
}

UGameInstance* FTBImGuiUtils::GetGameInstance()
{
	const UWorld* const CurrentWorld = GetWorld();
	if (!IsValid(CurrentWorld))
	{
		return nullptr;
	}
	
	return CurrentWorld->GetGameInstance();
}

TSharedPtr<SWidget> FTBImGuiUtils::GetViewportWidgetInternal(const ImGuiViewport* InViewport)
{
	if (FTBImGuiViewportData* const FoundViewportData = FTBImGuiViewportData::Find(InViewport))
	{
		if (FoundViewportData->ImGuiWidget.IsValid())
		{
			return FoundViewportData->ImGuiWidget.Pin();
		}
	}
	
	return nullptr;
}

TSharedPtr<FTBImGuiContext> FTBImGuiUtils::GetRuntimeContext()
{
	UTBImGuiSubsystem* const ImGuiSubsystem = UTBImGuiSubsystem::GetMutable();
	if (!IsValid(ImGuiSubsystem))
	{
		return nullptr;
	}
	
	return ImGuiSubsystem->GetContext();
}

TSharedPtr<FTBImGuiContext> FTBImGuiUtils::GetRuntimeContext(const UGameInstance* InGameInstance)
{
	if (!IsValid(InGameInstance))
	{
		return nullptr;
	}
	
	UTBImGuiSubsystem* const ImGuiSubsystem = InGameInstance->GetSubsystem<UTBImGuiSubsystem>();
	if (!IsValid(ImGuiSubsystem))
	{
		return nullptr;
	}
	
	return ImGuiSubsystem->GetContext();
}

TSharedPtr<FTBImGuiContext> FTBImGuiUtils::CreateWindowContext(const TSharedRef<SWindow>& InWindow, const FTBImGuiContextParams& InContextParams)
{
	const TSharedRef<FTBImGuiContext> Context = FTBImGuiContext::CreateContext(InContextParams);
	
	FTBImGuiContextScope ContextScope(Context);
	check(ContextScope.IsValid());
	
	if (FTBImGuiViewportData* const ViewportData = FTBImGuiViewportData::FindOrCreate(ImGui::GetMainViewport()))
	{
		ViewportData->Window = InWindow;
		const TSharedRef<SImGuiWidget> ImGuiWidget = SAssignNew(ViewportData->ImGuiWidget, SImGuiWidget)
			.IsOwnedByApp(false)
			.Context(Context);

		InWindow->SetContent(ImGuiWidget);
	}

	return Context;
}

FTBImGuiViewportData* FTBImGuiUtils::FindViewportForWindow(const TSharedPtr<SWindow>& InWindow)
{
	if (!InWindow.IsValid())
	{
		return nullptr;
	}

	for (ImGuiViewport* const Viewport : ImGui::GetPlatformIO().Viewports)
	{
		FTBImGuiViewportData* const ViewportData = FTBImGuiViewportData::Find(Viewport);
		if (!ViewportData)
		{
			continue;
		}
		
		if (ViewportData->Window == InWindow)
		{
			return ViewportData;
		}
	}

	return nullptr;
}

FTBImGuiViewportData* FTBImGuiUtils::FindViewportForWidget(const TSharedPtr<SWidget>& InWidget)
{
	if (!InWidget.IsValid())
	{
		return nullptr;
	}

	for (ImGuiViewport* const Viewport : ImGui::GetPlatformIO().Viewports)
	{
		FTBImGuiViewportData* const ViewportData = FTBImGuiViewportData::Find(Viewport);
		if (!ViewportData)
		{
			continue;
		}
		
		if (ViewportData->ImGuiWidget == InWidget)
		{
			return ViewportData;
		}
	}

	return nullptr;
}

void FTBImGuiUtils::SetAllViewportInputEnabled(bool bEnableInput)
{
	ImGui::ForEachViewport([bEnableInput] (ImGuiViewportP& InViewport)
	{
		SetViewportInputEnabled(&InViewport, bEnableInput);
		return true;
	});
}

void FTBImGuiUtils::SetViewportInputEnabled(const ImGuiViewport* InViewport, bool bEnableInput)
{
	if (!InViewport)
	{
		return;
	}
	
	if (const FTBImGuiViewportData* const ViewportData = FTBImGuiViewportData::Find(InViewport))
	{
		TSharedPtr<SImGuiWidget> ImGuiWidget = ViewportData->ImGuiWidget.Pin();
		if (!ImGuiWidget.IsValid())
		{
			UE_LOG(LogTBImGui, Warning, TEXT("ImGui Viewport ID [%i] has no overlay! Cannot update input mode for viewport! Continuing..."), InViewport->ID);
			return;
		}
		
		ImGuiWidget->SetInputEnabled(bEnableInput);
	}
}

void FTBImGuiUtils::FlushGameInput(const UGameInstance* InGameInstance)
{
	if (IsValid(InGameInstance))
	{
		for (ULocalPlayer* const LocalPlayer : InGameInstance->GetLocalPlayers())
		{
			if (!IsValid(LocalPlayer))
			{
				continue;
			}

			APlayerController* const PlayerController = LocalPlayer->GetPlayerController(LocalPlayer->GetWorld());
			if (IsValid(PlayerController))
			{
				PlayerController->FlushPressedKeys();
			}
		}
	}
}

void FTBImGuiUtils::EnableGameViewportInputPassthrough()
{
	TSharedPtr<SImGuiViewportWidget> ViewportWidget = GetViewportWidget<SImGuiViewportWidget>(ImGui::GetMainViewport());
	if (ViewportWidget.IsValid())
	{
		ViewportWidget->SetDisableInputPassthrough(false);
	}
}

void FTBImGuiUtils::DisableGameViewportInputPassthrough()
{
	TSharedPtr<SImGuiViewportWidget> ViewportWidget = GetViewportWidget<SImGuiViewportWidget>(ImGui::GetMainViewport());
	if (ViewportWidget.IsValid())
	{
		ViewportWidget->SetDisableInputPassthrough(true);
	}
}

#if WITH_IMPLOT3D
bool FTBImGuiUtils::ExtractMesh(const UStaticMesh* InMesh, TArray<FVector3f>& OutVertices, TArray<uint32>& OutIndices, const int32 LODIndex)
{
	OutVertices.Empty();
	OutIndices.Empty();
		 
	const FStaticMeshRenderData* const RenderData = IsValid(InMesh) ? InMesh->GetRenderData() : nullptr;
	if (!RenderData || !RenderData->LODResources.IsValidIndex(LODIndex))
	{
		return false;
	}

	const FStaticMeshLODResources& LOD = RenderData->LODResources[LODIndex];
	const FPositionVertexBuffer& Positions = LOD.VertexBuffers.PositionVertexBuffer;
	if (Positions.GetAllocatedSize() == 0 || LOD.IndexBuffer.GetIndexDataSize() == 0)
	{
		return false;
	}

	OutVertices.SetNumUninitialized(Positions.GetNumVertices());

	for (uint32 Index = 0; Index < Positions.GetNumVertices(); ++Index)
	{
		OutVertices[Index] = Positions.VertexPosition(Index);
	}
		
	LOD.IndexBuffer.GetCopy(OutIndices);
		
	return !OutVertices.IsEmpty() && OutIndices.Num() >= 3;
}
#endif

#if WITH_IMGUIZMO
bool FTBImGuiUtils::DrawTransformGizmo(const ULocalPlayer* InLocalPlayer, FTransform& OutTransform, ETBImGuiGizmoMode InMode, bool bWorldSpace, bool bReadOnly)
{
	if (InMode == ETBImGuiGizmoMode::None)
	{
		return false;
	}

	const ImGuiViewport* const Viewport = ImGui::GetMainViewport();
	if (!IsValid(InLocalPlayer) || !IsValid(InLocalPlayer->ViewportClient) || !Viewport)
	{
		return false;
	}

	FSceneViewProjectionData ProjectionData;
	if (!InLocalPlayer->GetProjectionData(InLocalPlayer->ViewportClient->Viewport, ProjectionData))
	{
		return false;
	}

	if (!ProjectionData.IsPerspectiveProjection())
	{
		return false;
	}
	
	// Setup near/far plane.
	const float NearPlane = GNearClippingPlane;
	constexpr float FarPlane = 1000000.0f;
	const float DepthScale = FarPlane  / (FarPlane  - NearPlane);
	FMatrix44f Projection(ProjectionData.ProjectionMatrix);
	Projection.M[2][2] = DepthScale;
	Projection.M[3][2] = -NearPlane * DepthScale;

	// ImGuizmo uses floats, so the transform is given relative to the camera to keep it precise.
	const FMatrix44f View(ProjectionData.ViewRotationMatrix);
	FTransform ViewTransform = OutTransform;
	ViewTransform.AddToTranslation(-ProjectionData.ViewOrigin);
	FMatrix44f Matrix(ViewTransform.ToMatrixWithScale());

	// Draw gizmo behind all other ImGui windows.
	ImGui::SetNextWindowViewport(Viewport->ID);
	ImGuizmo::BeginFrame();
	if (ImGuiWindow* const GizmoWindow = ImGui::FindWindowByName("gizmo"))
	{
		ImGui::BringWindowToDisplayBack(GizmoWindow);
	}
	
	const FIntRect& ViewRect = ProjectionData.GetConstrainedViewRect();
	const FVector2f ViewPosition(Viewport->Pos.x + ViewRect.Min.X, Viewport->Pos.y + ViewRect.Min.Y);
	const FVector2f ViewSize(ViewRect.Size());
	ImGuizmo::SetRect(ViewPosition.X, ViewPosition.Y, ViewSize.X, ViewSize.Y);
	ImGuizmo::SetOrthographic(false);
	ImGuizmo::Enable(!bReadOnly);
	
	ImGuizmo::OPERATION Operation = ImGuizmo::TRANSLATE;
	if (InMode == ETBImGuiGizmoMode::Rotate)
	{
		Operation = ImGuizmo::ROTATE;
	}
	else if (InMode == ETBImGuiGizmoMode::Scale)
	{
		Operation = ImGuizmo::SCALE;
	}
	
	// The ID keeps the gizmos of different windows apart.
	ImGuizmo::PushID(static_cast<int32>(ImGui::GetID("##TransformGizmo")));
	const ImGuizmo::MODE Mode = bWorldSpace ? ImGuizmo::WORLD : ImGuizmo::LOCAL;
	const bool bModified = ImGuizmo::Manipulate(&View.M[0][0], &Projection.M[0][0], Operation, Mode, &Matrix.M[0][0]);
	ImGuizmo::PopID();
	
	if (!bModified)
	{
		return false;
	}
	
	OutTransform.SetFromMatrix(FMatrix(Matrix));
	OutTransform.AddToTranslation(ProjectionData.ViewOrigin);
	return true;
}
#endif

#if WITH_NETIMGUI
namespace TBImGuiNetImGui
{
	/// @brief Send BGRA FColor pixels to NetImGui, which expects RGBA byte order.
	static void SendColors(ImTextureID InTextureID, TArray<FColor>& InOutPixels, int32 InSizeX, int32 InSizeY)
	{
		// FColor is stored as B, G, R, A. Swapping R and B gives R, G, B, A in memory.
		for (FColor& Pixel : InOutPixels)
		{
			Swap(Pixel.R, Pixel.B);
		}
		
		const uint32 ByteSize = static_cast<uint32>(InOutPixels.Num() * sizeof(FColor));
		NetImgui::SendDataTexture(InTextureID, InOutPixels.GetData(), static_cast<uint16>(InSizeX),
			static_cast<uint16>(InSizeY), NetImgui::eTexFormat::kTexFmtRGBA8, ByteSize);
	}
}

bool FTBImGuiUtils::SendTextureToNetImGui(UTexture2D* InTexture)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(FTBImGuiUtils_SendTextureToNetImGui);
	
	if (!IsValid(InTexture))
	{
		return false;
	}
	
	if (!NetImgui::IsConnected())
	{
		UE_LOG(LogTBImGui, Verbose, TEXT("Cannot send texture [%s] to NetImGui, not connected!"), *InTexture->GetName());
		return false;
	}
	
	const int32 SizeX = InTexture->GetSizeX();
	const int32 SizeY = InTexture->GetSizeY();
	
	// Fast path: If CPU bulk data is still resident and uncompressed 8 bit per channel.
	// Other formats (block compressed, HDR) are smaller/larger than 4 bytes per pixel and must go through the GPU path.
	FTexturePlatformData* const PlatformData = InTexture->GetPlatformData();
	const bool bReadableFormat = PlatformData && (PlatformData->PixelFormat == PF_B8G8R8A8 || PlatformData->PixelFormat == PF_R8G8B8A8);
	if (bReadableFormat && PlatformData->Mips.Num() > 0)
	{
		FTexture2DMipMap& Mip = PlatformData->Mips[0];
		const int64 ExpectedByteSize = static_cast<int64>(SizeX) * SizeY * sizeof(FColor);
		if (InTexture->NeverStream && Mip.BulkData.IsBulkDataLoaded() && Mip.BulkData.GetBulkDataSize() >= ExpectedByteSize)
		{
			if (const void* const Data = Mip.BulkData.Lock(LOCK_READ_ONLY))
			{
				if (PlatformData->PixelFormat == PF_R8G8B8A8)
				{
					NetImgui::SendDataTexture(InTexture, const_cast<void*>(Data), static_cast<uint16>(SizeX),
						static_cast<uint16>(SizeY), NetImgui::eTexFormat::kTexFmtRGBA8, static_cast<uint32>(ExpectedByteSize));
				}
				else
				{
					TArray<FColor> Pixels(static_cast<const FColor*>(Data), SizeX * SizeY);
					TBImGuiNetImGui::SendColors(InTexture, Pixels, SizeX, SizeY);
				}
			
				Mip.BulkData.Unlock();
				return true;
			}
		}
	}

	// Slower path: Blit the source into a transient render target.
	// We could read surface data, but the RHI could be block compressed which causes a crash.
	// This could be improved to check for block compression and do the cheaper read from the surface.
	
	UE_LOG(LogTBImGui, Verbose, TEXT("Falling back to GPU for reading [%s] texture data to send to NetImGui."), *InTexture->GetName());
	
	InTexture->SetForceMipLevelsToBeResident(1.0f, 0);
	InTexture->WaitForStreaming();
	
	FTextureResource* const TextureResource = InTexture->GetResource();
	if (!TextureResource)
	{
		UE_LOG(LogTBImGui, Warning, TEXT("Cannot send texture [%s] to NetImGui, no resource found on the game thread!"), *InTexture->GetName());
		return false;
	}
	
	UTextureRenderTarget2D* const RenderTarget = NewObject<UTextureRenderTarget2D>(GetTransientPackageAsObject(), NAME_None, RF_Transient);
	check(IsValid(RenderTarget));
	
	RenderTarget->ClearColor = FLinearColor::Transparent;
	RenderTarget->TargetGamma = 1.0f;
	RenderTarget->bAutoGenerateMips = false;
	RenderTarget->InitCustomFormat(SizeX, SizeY, PF_B8G8R8A8, false);
	RenderTarget->UpdateResourceImmediate(true);
	
	FTextureRenderTargetResource* const RenderTargetResource = RenderTarget->GameThread_GetRenderTargetResource();
	if (!RenderTargetResource)
	{
		return false;
	}
	
	FCanvas Canvas(RenderTargetResource, nullptr, FGameTime(), GMaxRHIFeatureLevel);
	Canvas.SetWriteDestinationAlpha(true);
	
	FCanvasTileItem Tile(FVector2D::ZeroVector, TextureResource, FVector2D(SizeX, SizeY), FLinearColor::White);
	Tile.BlendMode = SE_BLEND_Opaque;
	Canvas.DrawItem(Tile);
	Canvas.Flush_GameThread();
	
	TArray<FColor> Pixels;
	FReadSurfaceDataFlags ReadFlags(RCM_UNorm);
	ReadFlags.SetLinearToGamma(false);
	if (!RenderTargetResource->ReadPixels(Pixels, ReadFlags))
	{
		UE_LOG(LogTBImGui, Warning, TEXT("Cannot send texture [%s] to NetImGui, failed to read pixels!"), *InTexture->GetName());
		return false;
	}
	
	if (Pixels.Num() != SizeX * SizeY)
	{
		UE_LOG(LogTBImGui, Warning, TEXT("Cannot send texture [%s] to NetImGui, texture size differs from pixel data!"), *InTexture->GetName());
		return false;
	}
	
	TBImGuiNetImGui::SendColors(InTexture, Pixels, SizeX, SizeY);
	return true;
}

bool FTBImGuiUtils::SendTextureToNetImGui(UTextureRenderTarget2D* InTexture)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(FTBImGuiUtils_SendTextureToNetImGui_RenderTarget);
	
	if (!IsValid(InTexture))
	{
		return false;
	}
	
	if (!NetImgui::IsConnected())
	{
		UE_LOG(LogTBImGui, Verbose, TEXT("Cannot send texture [%s] to NetImGui, not connected!"), *InTexture->GetName());
		return false;
	}
	
	FTextureRenderTargetResource* const Resource = InTexture->GameThread_GetRenderTargetResource();
	if (!Resource)
	{
		UE_LOG(LogTBImGui, Warning, TEXT("Cannot send texture [%s] to NetImGui, no resource found on the game thread!"), *InTexture->GetName());
		return false;
	}
		
	TArray<FColor> Pixels;
	FReadSurfaceDataFlags ReadFlags(RCM_UNorm);
	ReadFlags.SetLinearToGamma(false);
	if (!Resource->ReadPixels(Pixels, ReadFlags))
	{
		UE_LOG(LogTBImGui, Warning, TEXT("Cannot send texture [%s] to NetImGui, failed to read pixels!"), *InTexture->GetName());
		return false;
	}
		
	const int32 SizeX = InTexture->SizeX;
	const int32 SizeY = InTexture->SizeY;
	if (Pixels.Num() != SizeX * SizeY)
	{
		UE_LOG(LogTBImGui, Warning, TEXT("Cannot send texture [%s] to NetImGui, texture size differs from pixel data!"), *InTexture->GetName());
		return false;
	}
	
	TBImGuiNetImGui::SendColors(InTexture, Pixels, SizeX, SizeY);
	return true;
}
#endif
