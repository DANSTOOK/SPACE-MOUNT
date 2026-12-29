// Space Mount - Systems/Inventory

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Systems/Inventory/ItemTypes.h"
#include "ItemDataAsset.generated.h"

class UTexture2D;
class UStaticMesh;
class UMaterialInterface;

/**
 * Definicion inmutable de un item. Un Data Asset por item (DA_Helio3, DA_Chatarra,
 * DA_Moscovio115...). Nunca guarda estado de runtime: la cantidad vive en FInventorySlot.
 *
 * ItemID es la clave canonica que usan el crafteo y los objetivos de mision,
 * de modo que nada dependa de la ruta del asset.
 */
UCLASS(BlueprintType, meta = (DisplayName = "Item Data Asset"))
class SPACEMOUNT_API UItemDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Identificador unico y estable. Ej: "Helio3", "Chatarra", "Moscovio115". */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identidad", meta = (DisplayPriority = "1"))
	FName ItemID;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identidad", meta = (DisplayPriority = "2"))
	FText DisplayName;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identidad", meta = (MultiLine = "true"))
	FText Description;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identidad")
	EItemType ItemType = EItemType::Resource;

	/** Unidades maximas por casilla. 1 = no apilable (armas, herramientas). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Inventario", meta = (ClampMin = "1", UIMin = "1"))
	int32 MaxStack = 40;

	/**
	 * Objeto unico: solo cabe UNO en toda la mochila, no uno por casilla.
	 * Pensado para armas y herramientas: se recoge una pistola laser, no cinco.
	 * Con esto puesto, MaxStack deberia ser 1.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Inventario")
	bool bUnique = false;

	/** Kg por unidad. Reservado para el limite de carga del traje. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Inventario", meta = (ClampMin = "0.0", Units = "Kilograms"))
	float WeightPerUnit = 0.0f;

	/** Soft refs: la UI y los pickups cargan bajo demanda, no al arrancar. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Presentacion")
	TSoftObjectPtr<UTexture2D> Icon;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Presentacion")
	TSoftObjectPtr<UStaticMesh> WorldMesh;

	/**
	 * Material del objeto tirado en el suelo.
	 *
	 * Vive en el item y no en cada actor colocado a mano: los pickups del mapa
	 * llevaban su MI_ puesto uno a uno, asi que lo que soltabas desde la mochila
	 * nacia sin material y salia con el cuadriculado por defecto del motor.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Presentacion")
	TSoftObjectPtr<UMaterialInterface> WorldMaterial;

	bool IsStackable() const { return MaxStack > 1; }

	//~ Begin UPrimaryDataAsset Interface
	virtual FPrimaryAssetId GetPrimaryAssetId() const override;
	//~ End UPrimaryDataAsset Interface

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};
