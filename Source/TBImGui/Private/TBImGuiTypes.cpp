// Copyright Lewis Scrivens. All Rights Reserved.

#include "TBImGuiTypes.h"

#include <Engine/GameInstance.h>

THIRD_PARTY_INCLUDES_START
#include <imgui.h>
#if WITH_IMPLOT
#include <implot.h>
#endif
#if WITH_IMPLOT3D
#include <implot3d.h>
#endif
THIRD_PARTY_INCLUDES_END

#include "TBImGuiContext.h"
#include "TBImGuiUtils.h"

FTBImGuiViewportData* FTBImGuiViewportData::Find(const ImGuiViewport* InViewport)
{
	return static_cast<FTBImGuiViewportData*>(InViewport->PlatformUserData);
}

FTBImGuiViewportData* FTBImGuiViewportData::FindOrCreate(ImGuiViewport* InViewport)
{
	if (FTBImGuiViewportData* const FoundViewportData = Find(InViewport))
	{
		return FoundViewportData;
	}
	
	FTBImGuiViewportData* const NewViewportData = new FTBImGuiViewportData();
	InViewport->PlatformUserData = NewViewportData;
	return NewViewportData;
}

FTBImGuiContextScope::FTBImGuiContextScope()
	: FTBImGuiContextScope(FTBImGuiUtils::GetRuntimeContext())
{
}

FTBImGuiContextScope::FTBImGuiContextScope(const UGameInstance* InGameInstance)
	: FTBImGuiContextScope(FTBImGuiUtils::GetRuntimeContext(InGameInstance))
{
}

FTBImGuiContextScope::FTBImGuiContextScope(const TSharedPtr<FTBImGuiContext>& InContext)
	: Context(InContext)
{
	PrevContext = ImGui::GetCurrentContext();
	
#if WITH_IMPLOT
	PrevPlotContext = ImPlot::GetCurrentContext();
#endif
	
#if WITH_IMPLOT3D
	PrevPlot3DContext = ImPlot3D::GetCurrentContext();
#endif
	
	if (Context.IsValid())
	{
		ImGui::SetCurrentContext(Context->GetImGuiContext());
		
#if WITH_IMPLOT
		ImPlot::SetCurrentContext(Context->GetImPlotContext());
#endif
		
#if WITH_IMPLOT3D
		ImPlot3D::SetCurrentContext(Context->GetImPlot3DContext());
#endif
	}
	else
	{
		ImGui::SetCurrentContext(nullptr);
		
#if WITH_IMPLOT
		ImPlot::SetCurrentContext(nullptr);
#endif
		
#if WITH_IMPLOT3D
		ImPlot3D::SetCurrentContext(nullptr);
#endif
	}
}

FTBImGuiContextScope::~FTBImGuiContextScope()
{
	ImGui::SetCurrentContext(PrevContext);
	
#if WITH_IMPLOT
	ImPlot::SetCurrentContext(PrevPlotContext);
#endif
	
#if WITH_IMPLOT3D
	ImPlot3D::SetCurrentContext(PrevPlot3DContext);
#endif
}

bool FTBImGuiContextScope::IsValid() const
{
	return Context.IsValid();
}

FTBImGuiContext* FTBImGuiContextScope::operator->() const
{
	return Context.operator->();
}

TSharedRef<FTBImGuiContext> FTBImGuiContextScope::GetContext() const
{
	return Context.ToSharedRef();
}

void FTBImGuiDataContainer::AddData(const FInstancedStruct& InData)
{
	RemoveData(InData.GetScriptStruct());
	DataContainer.Add(InData);
}

void FTBImGuiDataContainer::RemoveData(const FInstancedStruct& InData)
{
	if (DataContainer.Contains(InData))
	{
		DataContainer.Remove(InData);
	}
}

void FTBImGuiDataContainer::RemoveData(const UScriptStruct* InStructType)
{
	const int32 DataIndex = GetDataIndex(InStructType);
	if (DataContainer.IsValidIndex(DataIndex))
	{
		RemoveDataAt(DataIndex);
	}
}

void FTBImGuiDataContainer::RemoveDataAt(const int32 InIndex)
{
	if (DataContainer.IsValidIndex(InIndex))
	{
		DataContainer.RemoveAt(InIndex);
	}
}

bool FTBImGuiDataContainer::HasData(const UScriptStruct* InStructType) const
{
	return GetDataIndex(InStructType) >= 0;
}

int32 FTBImGuiDataContainer::GetDataIndex(const UScriptStruct* InStructType) const
{
	if (!IsValid(InStructType))
	{
		return INDEX_NONE;
	}
	
	for (int32 i = 0; i < DataContainer.Num(); i++)
	{
		if (DataContainer[i].GetScriptStruct() == InStructType)
		{
			return i;
		}
	}
	
	return INDEX_NONE;
}

const FInstancedStruct* FTBImGuiDataContainer::GetData(const UScriptStruct* InStructType) const
{
	if (!IsValid(InStructType))
	{
		return nullptr;
	}
	
	const int32 DataIndex = GetDataIndex(InStructType);
	return GetData(DataIndex);
}

const FInstancedStruct& FTBImGuiDataContainer::GetDataChecked(const UScriptStruct* InStructType) const
{
	ensureMsgf(InStructType != nullptr, TEXT("Error: Passed in null struct type!"));
	const int32 DataIndex = GetDataIndex(InStructType);
	return GetDataChecked(DataIndex);
}

const FInstancedStruct* FTBImGuiDataContainer::GetData(const int32 InIndex) const
{
	if (!DataContainer.IsValidIndex(InIndex))
	{
		return nullptr;
	}
	
	return &DataContainer[InIndex];
}

const FInstancedStruct& FTBImGuiDataContainer::GetDataChecked(const int32 InIndex) const
{
	ensureMsgf(DataContainer.IsValidIndex(InIndex), TEXT("Error: Use HasData or GetDataIndex to ensure data exists first!"));
	return DataContainer[InIndex];
}

FInstancedStruct* FTBImGuiDataContainer::GetMutableData(const UScriptStruct* InStructType)
{
	if (!IsValid(InStructType))
	{
		return nullptr;
	}
	
	const int32 DataIndex = GetDataIndex(InStructType);
	return GetMutableData(DataIndex);
}

FInstancedStruct& FTBImGuiDataContainer::GetMutableDataChecked(const UScriptStruct* InStructType)
{
	ensureMsgf(InStructType != nullptr, TEXT("Error: Passed in null struct type!"));
	const int32 DataIndex = GetDataIndex(InStructType);
	return GetMutableDataChecked(DataIndex);
}

FInstancedStruct* FTBImGuiDataContainer::GetMutableData(const int32 InIndex)
{
	if (!DataContainer.IsValidIndex(InIndex))
	{
		return nullptr;
	}
	
	return &DataContainer[InIndex];
}

FInstancedStruct& FTBImGuiDataContainer::GetMutableDataChecked(const int32 InIndex)
{
	ensureMsgf(DataContainer.IsValidIndex(InIndex), TEXT("Error: Use HasData or GetDataIndex to ensure data exists first!"));
	return DataContainer[InIndex];
}

FInstancedStruct FTBImGuiDataContainer::CopyData(const UScriptStruct* InStructType)
{
	const int32 DataIndex = GetDataIndex(InStructType);
	return CopyData(DataIndex);
}

FInstancedStruct FTBImGuiDataContainer::CopyData(const int32 InIndex)
{
	if (!DataContainer.IsValidIndex(InIndex))
	{
		return FInstancedStruct();
	}
	
	return DataContainer[InIndex];
}

FInstancedStruct& FTBImGuiDataContainer::FindOrAddData(const UScriptStruct* InStructType)
{
	const int32 DataIndex = GetDataIndex(InStructType);
	if (DataContainer.IsValidIndex(DataIndex))
	{
		return GetMutableDataChecked(DataIndex);
	}
	
	FInstancedStruct InstancedData;
	InstancedData.InitializeAs(InStructType, nullptr);
	return DataContainer.Add_GetRef(InstancedData);
}
