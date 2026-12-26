// Copyright Lewis Scrivens. All Rights Reserved.

#pragma once

#include <Math/Vector2D.h>
#include <UObject/ObjectMacros.h>
#include <StructUtils/InstancedStruct.h>

#include "TBImGuiTypes.generated.h"

class UGameInstance;
class SWindow;

class SImGuiWidget;
class FTBImGuiContext;

struct ImGuiViewport;
struct ImGuiContext;

#if WITH_IMPLOT
struct ImPlotContext;
#endif

#if WITH_IMPLOT3D
struct ImPlot3DContext;
#endif

UENUM()
enum class ETBImGuiInputMode : uint8
{
	All,				// Input is enabled for all viewports.
	MainViewportOnly,	// Input is enabled for the main viewport only.
	ViewportsOnly,		// Input is enabled for all viewports except the main viewport.
	None				// Input is disabled for all viewports.
};

UENUM()
enum class ETBImGuiViewportMode : uint8
{
	Single,		// Only the main viewport will be considered.
	Multiple,	// Windows can be dragged out of the main viewport.
	PerWindow	// All windows are assigned their own viewport.
};

UENUM()
enum class ETBImGuiGizmoMode : uint8
{
	None,		// No gizmo is drawn.
	Translate,	// Drag the location.
	Rotate,		// Drag the rotation.
	Scale		// Drag the scale.
};

/// @brief Viewport data binding for tracking Unreal Engine windows/widgets 
/// created for their ImGui counterpart viewports.
struct TBIMGUI_API FTBImGuiViewportData
{
	/// @brief Returns the mutable existing viewport data.
	static FTBImGuiViewportData* Find(const ImGuiViewport* InViewport);
	
	/// @brief Returns the mutable existing viewport data or creates one
	static FTBImGuiViewportData* FindOrCreate(ImGuiViewport* InViewport);
	
	TWeakPtr<SWindow> Window = nullptr;
	TWeakPtr<SImGuiWidget> ImGuiWidget = nullptr;
};

/// @brief Scope utility class to set the current ImGui and 
/// ImPlot context for the given FTBImGuiContext.
struct TBIMGUI_API FTBImGuiContextScope
{
	FTBImGuiContextScope(); // Runtime only!
	FTBImGuiContextScope(const UGameInstance* InGameInstance); // Runtime only!
	FTBImGuiContextScope(const TSharedPtr<FTBImGuiContext>& InContext);
	~FTBImGuiContextScope();
	
	/// Returns true if the managed ImGui context is valid.
	bool IsValid() const;
	
	/// Access to the Unreal ImGui context.
	FTBImGuiContext* operator->() const;
	
	/// @brief Returns the Unreal ImGui context.
	TSharedRef<FTBImGuiContext> GetContext() const;

private:
	
	TSharedPtr<FTBImGuiContext> Context = nullptr;
	
	ImGuiContext* PrevContext = nullptr;
	
#if WITH_IMPLOT
	ImPlotContext* PrevPlotContext = nullptr;
#endif
	
#if WITH_IMPLOT3D
	ImPlot3DContext* PrevPlot3DContext = nullptr;
#endif
};

/// @brief Utility ring buffer for use with ImPlot and ImGui.
template <typename ElementType>
struct TTBImGuiRingBuffer
{
	TTBImGuiRingBuffer(int32 MaxItems)
		: WriteOffset(0)
	{
		Storage.Empty(MaxItems);
	}

	int32 Num() const
	{
		return Storage.Num();
	}

	int32 ArrayMax() const
	{
		return Storage.GetSlack() + Storage.Num();
	}
	
	int32 GetWriteOffset() const
	{
		return WriteOffset;
	}
	
	int32 GetOldestIndex() const
	{
		return Num() < ArrayMax() ? 0 : WriteOffset;
	}
	
	bool IsValidIndex(int32 Index) const
	{
		return Storage.IsValidIndex(Index);
	}
	
	ElementType* GetData()
	{
		return Storage.GetData();
	}
	
	const ElementType& GetElement(int32 Index) const
	{
		return Storage[Index];
	}
	
	ElementType& GetMutableElement(int32 Index)
	{
		return Storage[Index];
	}
	
	void AddElement(const ElementType& Element)
	{
		ElementType& NewElement = WriteNewElementInitialized();
		NewElement = Element;
	}
	
	ElementType& WriteNewElementUninitialized()
	{
		const int32 OldWriteIndex = WriteOffset;
		WriteOffset = (WriteOffset + 1) % ArrayMax();

		if (Storage.GetSlack())
		{
			Storage.AddUninitialized(1);
		}
		
		return Storage[OldWriteIndex];
	}

	ElementType& WriteNewElementInitialized()
	{
		const int32 OldWriteIndex = WriteOffset;
		WriteOffset = (WriteOffset + 1) % ArrayMax();

		if (Storage.GetSlack())
		{
			Storage.Add(ElementType());
		}
		else
		{
			Storage[OldWriteIndex] = ElementType();
		}
		
		return Storage[OldWriteIndex];
	}

private:
	
	TArray<ElementType> Storage;
	int32 WriteOffset;
};

/// @brief Container of instanced struct data.
struct TBIMGUI_API FTBImGuiDataContainer
{
	/// @brief Add data to the container.
	void AddData(const FInstancedStruct& InData);

	/// @brief Remove data from the container.
	void RemoveData(const FInstancedStruct& InData);

	/// @brief Remove data from the container by struct class type.
	void RemoveData(const UScriptStruct* InStructType);

	/// @brief Remove data from the container at the given index.
	void RemoveDataAt(const int32 InIndex);

	/// @brief Returns true if the given struct class type exists within the container. False if not.
	bool HasData(const UScriptStruct* InStructType) const;

	/// @brief Get the data index within the container data array using the given struct class.
	int32 GetDataIndex(const UScriptStruct* InStructType) const;

	/// @brief Get the data from the container using the given struct class.
	const FInstancedStruct* GetData(const UScriptStruct* InStructType) const;
	
	/// @brief Get the data from the container using the given struct class.
	/// @note Use HasData to ensure the data exists first!
	const FInstancedStruct& GetDataChecked(const UScriptStruct* InStructType) const;

	/// @brief Get the data from the container at the given index.
	const FInstancedStruct* GetData(const int32 InIndex) const;
	
	/// @brief Get the data from the container at the given index.
	/// @note Use HasData to ensure the data exists first!
	const FInstancedStruct& GetDataChecked(const int32 InIndex) const;
	
	/// @brief Get the mutable data from the container using the given struct class.
	FInstancedStruct* GetMutableData(const UScriptStruct* InStructType);
	
	/// @brief Get the mutable data from the container using the given struct class.
	/// @note Use HasData to ensure the data exists first!
	FInstancedStruct& GetMutableDataChecked(const UScriptStruct* InStructType);

	/// @brief Get the mutable data from the container at the given index.
	FInstancedStruct* GetMutableData(const int32 InIndex);
	
	/// @brief Get the mutable data from the container at the given index.
	/// @note Use HasData to ensure the data exists first!
	FInstancedStruct& GetMutableDataChecked(const int32 InIndex);

	/// @brief Make a copy of the data in the container of the given struct class type.
	FInstancedStruct CopyData(const UScriptStruct* InStructType);

	/// @brief Make a copy of the data in the container at the given index.
	FInstancedStruct CopyData(const int32 InIndex);

	/// @brief Find or add a struct type to the container and return its mutable data.
	FInstancedStruct& FindOrAddData(const UScriptStruct* InStructType);

	/// @brief Clear the container of all of its elements.
	FORCEINLINE void Empty()
	{
		DataContainer.Empty();
	}
	
	/// @brief Is the container empty?
	FORCEINLINE bool IsEmpty() const
	{
		return DataContainer.Num() <= 0;
	}
	
	/// @brief Return the number of elements in the container.
	FORCEINLINE int32 Num() const
	{
		return DataContainer.Num();
	}
	
	/// @brief Return the container data array.
	FORCEINLINE TArray<FInstancedStruct> GetDataContainer() const
	{
		return DataContainer;
	}
	
	/// @brief Add data to the container by type.
	template<typename T>
	void AddDataByType(const T& InData)
	{
		const int32 DataIndex = GetDataIndex(T::StaticStruct());
		if (DataContainer.IsValidIndex(DataIndex))
		{
			DataContainer.RemoveAt(DataIndex);
		}
		
		DataContainer.Add(FInstancedStruct::Make(InData));
	}

	/// @brief Remove data from the container by type.
	template<typename T>
	FORCEINLINE void RemoveDataByType()
	{
		RemoveData(T::StaticStruct());
	}

	/// @brief Returns true if the given type exists within the container. False if not.
	template<typename T>
	FORCEINLINE bool HasData() const
	{
		return HasData(T::StaticStruct());
	}

	/// @brief Get the data index within the container data array for the given type.
	/// @returns INDEX_NONE if the type does not exist.
	template<typename T>
	FORCEINLINE int32 GetDataIndex() const
	{
		return GetDataIndex(T::StaticStruct());
	}
	
	/// @brief Get the data type from the container.
	template<typename T>
	FORCEINLINE const T* GetDataByType() const
	{
		const FInstancedStruct* const Data = GetData(T::StaticStruct());
		if (!Data)
		{
			return nullptr;
		}
		
		return Data->GetPtr<T>();
	}

	/// @brief Get the data type from the container.
	/// @note Use HasData to ensure the data exists first!
	template<typename T>
	FORCEINLINE const T& GetDataByTypeChecked() const
	{
		const FInstancedStruct& Data = GetDataChecked(T::StaticStruct());
		return Data.Get<T>();
	}

	/// @brief Get the mutable data type from the container.
	template<typename T>
	FORCEINLINE T& GetMutableDataByType()
	{
		FInstancedStruct* const Data = GetMutableData(T::StaticStruct());
		if (!Data)
		{
			return nullptr;
		}
		
		return Data->GetMutablePtr<T>();
	}
	
	/// @brief Get the mutable data type from the container.
	/// @note Use HasData to ensure the data exists first!
	template<typename T>
	FORCEINLINE T& GetMutableDataByTypeChecked()
	{
		FInstancedStruct& Data = GetMutableDataChecked(T::StaticStruct());
		return Data.GetMutable<T>();
	}

	/// @brief Make a copy of the data type in the container.
	template<typename T>
	FORCEINLINE T CopyDataByType()
	{
		FInstancedStruct Data = CopyData(T::StaticStruct());
		return Data.Get<T>();
	}

	/// @brief Find or add a struct type to the container and return its mutable data.
	template<typename T>
	FORCEINLINE T& FindOrAddDataByType()
	{
		FInstancedStruct& Data = FindOrAddData(T::StaticStruct());
		return Data.GetMutable<T>();
	}
	
	FORCEINLINE bool operator==(const FTBImGuiDataContainer& Other) const
	{
		return DataContainer == Other.DataContainer;
	}

	FORCEINLINE bool operator!=(const FTBImGuiDataContainer& Other) const
	{
		return DataContainer != Other.DataContainer;
	}

protected:

	TArray<FInstancedStruct> DataContainer;
};
