// Space Mount - Systems/Inventory

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Systems/Inventory/ItemTypes.h"
#include "InventoryComponent.generated.h"

class UItemDataAsset;

/** La UI se refresca con esto. Sin parametros: el widget relee GetSlots() bajo demanda. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnInventoryUpdated);

/** Para feedback puntual: toast de "+3 Helio-3", sonido de recogida, VFX. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnItemAdded, UItemDataAsset*, Item, int32, Amount);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnItemRemoved, UItemDataAsset*, Item, int32, Amount);

/**
 * Inventario de casillas con apilado. Se adjunta al personaje jugable.
 *
 * Dirigido por eventos: no usa Tick. Cualquier mutacion emite OnInventoryUpdated,
 * por lo que la UI nunca consulta en bucle ni conoce al propietario.
 */
UCLASS(ClassGroup = (SpaceMount), meta = (BlueprintSpawnableComponent, DisplayName = "Inventory Component"))
class SPACEMOUNT_API UInventoryComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UInventoryComponent();

	/** Se dispara tras cualquier cambio en las casillas. */
	UPROPERTY(BlueprintAssignable, Category = "Space Mount|Inventory|Events")
	FOnInventoryUpdated OnInventoryUpdated;

	UPROPERTY(BlueprintAssignable, Category = "Space Mount|Inventory|Events")
	FOnItemAdded OnItemAdded;

	UPROPERTY(BlueprintAssignable, Category = "Space Mount|Inventory|Events")
	FOnItemRemoved OnItemRemoved;

	/**
	 * Mete Amount unidades, rellenando primero stacks parciales del mismo item
	 * y luego casillas vacias.
	 * @return unidades realmente anadidas (0 si no cabe nada; < Amount si cabe solo parte).
	 */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Inventory")
	int32 AddItem(UItemDataAsset* Item, int32 Amount = 1);

	/**
	 * Quita Amount unidades empezando por los stacks mas pequenos.
	 * @return unidades realmente retiradas.
	 */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Inventory")
	int32 RemoveItem(UItemDataAsset* Item, int32 Amount = 1);

	/** Igual que RemoveItem pero por clave: lo que usara el crafteo. */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Inventory")
	int32 RemoveItemByID(FName ItemID, int32 Amount = 1);

	/** Vacia una casilla concreta y devuelve lo que contenia. */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Inventory")
	bool DropSlot(int32 SlotIndex, FInventorySlot& OutRemoved);

	/**
	 * Saca Amount unidades de una casilla sin vaciarla del todo.
	 * Es lo que necesita "soltar 5 de 40": el resto se queda donde estaba.
	 */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Inventory")
	bool TakeFromSlot(int32 SlotIndex, int32 Amount, FInventorySlot& OutRemoved);

	/**
	 * Parte una pila: mueve Amount unidades a la primera casilla vacia.
	 * Devuelve el indice de la casilla nueva, o INDEX_NONE si no cabe o no tiene sentido.
	 */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Inventory")
	int32 SplitSlot(int32 SlotIndex, int32 Amount);

	/**
	 * Suelta una casilla sobre otra, que es lo que hace arrastrar en la rejilla:
	 * mismo item, apila lo que quepa y deja el sobrante en origen; distinto item
	 * (o destino vacio), las intercambia.
	 */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Inventory")
	bool MoveSlot(int32 FromIndex, int32 ToIndex);

	UFUNCTION(BlueprintPure, Category = "Space Mount|Inventory")
	int32 GetItemCount(FName ItemID) const;

	UFUNCTION(BlueprintPure, Category = "Space Mount|Inventory")
	bool HasItem(FName ItemID, int32 Amount = 1) const;

	/** Cuantas unidades de Item aceptaria ahora mismo. Lo consulta el pickup antes de darse. */
	UFUNCTION(BlueprintPure, Category = "Space Mount|Inventory")
	int32 GetAcceptableAmount(const UItemDataAsset* Item) const;

	UFUNCTION(BlueprintPure, Category = "Space Mount|Inventory")
	const TArray<FInventorySlot>& GetSlots() const { return Slots; }

	UFUNCTION(BlueprintPure, Category = "Space Mount|Inventory")
	int32 GetNumSlots() const { return Slots.Num(); }

	UFUNCTION(BlueprintPure, Category = "Space Mount|Inventory")
	bool IsFull() const;

	/** Peso total transportado. Para el limite de carga del traje. */
	UFUNCTION(BlueprintPure, Category = "Space Mount|Inventory")
	float GetTotalWeight() const;

	/** Helper de depuracion: vuelca el inventario al log. */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Inventory|Debug", meta = (DevelopmentOnly))
	void DebugLogInventory() const;

protected:
	//~ Begin UActorComponent Interface
	virtual void OnRegister() override;
	virtual void BeginPlay() override;
	//~ End UActorComponent Interface

	/** Numero de casillas del contenedor. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Inventory", meta = (ClampMin = "1", UIMin = "1"))
	int32 NumSlots = 40;

	/** Items con los que arranca. Se reparten en BeginPlay respetando MaxStack. */
	UPROPERTY(EditDefaultsOnly, Category = "Space Mount|Inventory")
	TArray<FInventorySlot> StartingItems;

private:
	/** Estado de runtime. Longitud fija = NumSlots; las vacias tienen Item == nullptr. */
	UPROPERTY(Transient)
	TArray<FInventorySlot> Slots;

	int32 FindFirstEmptySlot() const;
};
