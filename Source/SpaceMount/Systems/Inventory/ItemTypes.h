// Space Mount - Systems/Inventory

#pragma once

#include "CoreMinimal.h"
#include "ItemTypes.generated.h"

class UItemDataAsset;

/** Categoria funcional de un item. Define que sistemas pueden consumirlo. */
UENUM(BlueprintType)
enum class EItemType : uint8
{
	None		UMETA(DisplayName = "Ninguno"),
	Resource	UMETA(DisplayName = "Recurso"),
	Consumable	UMETA(DisplayName = "Consumible"),
	Tool		UMETA(DisplayName = "Herramienta"),
	Weapon		UMETA(DisplayName = "Arma"),
	Artifact	UMETA(DisplayName = "Artefacto")
};

/**
 * Una casilla del inventario. Representa un stack: item + cantidad.
 * Una casilla vacia tiene Item == nullptr y Quantity == 0.
 */
USTRUCT(BlueprintType)
struct SPACEMOUNT_API FInventorySlot
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Slot")
	TObjectPtr<UItemDataAsset> Item = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Slot", meta = (ClampMin = "0"))
	int32 Quantity = 0;

	FInventorySlot() = default;

	FInventorySlot(UItemDataAsset* InItem, int32 InQuantity)
		: Item(InItem), Quantity(InQuantity)
	{
	}

	bool IsEmpty() const { return Item == nullptr || Quantity <= 0; }

	/** Vacia la casilla sin desasignar el array. */
	void Clear()
	{
		Item = nullptr;
		Quantity = 0;
	}

	bool operator==(const FInventorySlot& Other) const
	{
		return Item == Other.Item && Quantity == Other.Quantity;
	}
};
