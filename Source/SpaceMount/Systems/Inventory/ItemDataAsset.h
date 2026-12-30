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

	/**
	 * Tamano de la malla del objeto tirado, multiplicando a la escala del actor.
	 *
	 * Hace falta porque WorldMesh cambia la malla pero no el tamano: el pickup
	 * nace pensado para un cubo de 100 cm, asi que una pistola de 40 cm o una
	 * caja de 300 salen ridiculas o enormes. Esto lo arregla en el catalogo, que
	 * es donde se sabe cuanto mide cada cosa, y no actor por actor en el mapa.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Presentacion", meta = (ClampMin = "0.01"))
	float WorldScale = 1.0f;

	/**
	 * Fraccion de la vida MAXIMA que devuelve al usarse. 0 = no cura.
	 * 0.5 = medio botiquin, 1.0 = lo deja a tope desde donde sea.
	 *
	 * Va aqui y no en una subclase de item a proposito: los 22 items ya existen
	 * como instancias de UItemDataAsset, y cambiarles la clase obliga a
	 * recrearlos uno a uno. Dos campos opcionales no estorban a los que no curan.
	 *
	 * Es fraccion del maximo y no de lo que falta: "la mitad" tiene que querer
	 * decir siempre lo mismo, y con 10 de vida curar la mitad de lo que falta
	 * seria no curar nada.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Uso", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0"))
	float HealFraction = 0.0f;

	/** Si se gasta una unidad al usarlo. Un botiquin si; una linterna no. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Uso")
	bool bConsumeOnUse = false;

	/**
	 * Que actor se genera en la mano al elegir este objeto en la barra rapida.
	 *
	 * Es AActor y no AWeaponBase para que el inventario no tenga que saber que
	 * existen las armas: una linterna o un escaner se montan por el mismo sitio.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Uso")
	TSoftClassPtr<AActor> EquipActorClass;

	/** True si al usarlo pasa algo. De momento, solo curar. */
	bool IsUsable() const { return HealFraction > 0.0f; }

	bool IsStackable() const { return MaxStack > 1; }

	//~ Begin UPrimaryDataAsset Interface
	virtual FPrimaryAssetId GetPrimaryAssetId() const override;
	//~ End UPrimaryDataAsset Interface

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};
