// Space Mount - Systems/Inventory

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Systems/Inventory/ItemTypes.h"
#include "InventoryComponent.generated.h"

class UItemDataAsset;
class APickupActorBase;

/** La UI se refresca con esto. Sin parametros: el widget relee GetSlots() bajo demanda. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnInventoryUpdated);

/**
 * La casilla marcada ha cambiado.
 *
 * Va aparte de OnInventoryUpdated y ESO ES EL ARREGLO DE UN FALLO CONCRETO:
 * marcar emitia el de siempre, el menu respondia con ClearChildren y rehacia
 * las cuarenta celdas, y eso DESTRUIA la celda que tenias bajo el raton justo
 * despues de que pidiera el arrastre. Resultado: el primer clic solo marcaba
 * y hacia falta un segundo para poder mover nada.
 *
 * Marcar no cambia el contenido de ninguna casilla: es un color de borde y
 * una ficha. No tiene por que repintar la rejilla entera.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMarkedSlotChanged, int32, Index);

/** Para feedback puntual: toast de "+3 Helio-3", sonido de recogida, VFX. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnItemAdded, UItemDataAsset*, Item, int32, Amount);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnItemRemoved, UItemDataAsset*, Item, int32, Amount);

/** La barra rapida cambio de casilla seleccionada: lo escucha el HUD. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnHotbarSelectionChanged, int32, SlotIndex, UItemDataAsset*, Item);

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

	/** Solo cambia el borde y la ficha: la rejilla NO se rehace. */
	UPROPERTY(BlueprintAssignable, Category = "Space Mount|Inventario")
	FOnMarkedSlotChanged OnMarkedSlotChanged;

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
	 * Vacia la casilla y deja lo que tenia en el suelo, delante del propietario.
	 * Devuelve el pickup creado, o nullptr si no se pudo: en ese caso la casilla
	 * NO se toca, para que un fallo al generar el actor no evapore el objeto.
	 */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Inventory")
	APickupActorBase* DropSlotToWorld(int32 SlotIndex);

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

	/**
	 * Escribe el contenido entero de golpe, casilla por casilla.
	 *
	 * Existe para cargar una partida y NO para jugar: el camino normal es
	 * AddItem, que respeta el apilado y bUnique. Aqui el reparto ya venia
	 * decidido de la partida guardada, y reconstruirlo con AddItem recolocaria
	 * las pilas en otras casillas.
	 *
	 * No cambia el numero de casillas: recorta o rellena con vacias hasta
	 * NumSlots, para que un guardado viejo con otra capacidad no rompa nada.
	 */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Inventory")
	void RestoreSlots(const TArray<FInventorySlot>& NewSlots);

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

	UPROPERTY(BlueprintAssignable, Category = "Space Mount|Inventory|Events")
	FOnHotbarSelectionChanged OnHotbarSelectionChanged;

	// --- Transferencia entre inventarios: lo que hace un cofre -------------

	/**
	 * Mueve una casilla de ESTE inventario al de Target. Amount < 0 significa
	 * la pila entera. Mete lo que quepa y deja el resto donde estaba, para que
	 * "coger" de un cofre lleno nunca haga desaparecer nada.
	 * @return unidades realmente transferidas.
	 */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Inventory|Transferencia")
	int32 TransferSlotTo(UInventoryComponent* Target, int32 SlotIndex, int32 Amount = -1);

	/**
	 * Vuelca este inventario entero en Target hasta donde quepa: el boton
	 * "Coger todo" del cofre.
	 * @return unidades totales transferidas.
	 */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Inventory|Transferencia")
	int32 TransferAllTo(UInventoryComponent* Target);

	/**
	 * Como TransferSlotTo, pero a una casilla CONCRETA del destino: es lo que
	 * hace falta para arrastrar del cofre a la ranura 5 de la barra y que caiga
	 * ahi, y no donde AddItem decida.
	 *
	 * Mismas reglas que MoveSlot dentro de un inventario: misma pila, apila lo
	 * que quepa; destino vacio, la ocupa; distinto item, las intercambia (solo
	 * si se mueve la pila entera, un intercambio a medias no significa nada).
	 *
	 * @return unidades realmente transferidas.
	 */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Inventory|Transferencia")
	int32 TransferSlotToIndex(UInventoryComponent* Target, int32 SlotIndex, int32 TargetIndex, int32 Amount = -1);

	// --- Casilla marcada: el clic en la rejilla -----------------------------
	//
	// Marcar NO es empunar. La barra rapida dice que llevas en la mano
	// (SelectedHotbarSlot); esto dice sobre que casilla va a actuar la siguiente
	// tecla, que es lo que hacia falta para ver cual del cofre estas cogiendo.
	// Vive en el inventario y no en el widget para que sobreviva a cada
	// repintado de la rejilla, que destruye y recrea las celdas.

	/** Casilla marcada, o INDEX_NONE si ninguna o si la marcada ya se vacio. */
	UFUNCTION(BlueprintPure, Category = "Space Mount|Inventory|Marcada")
	int32 GetMarkedSlot() const;

	/** Marca una casilla. Fuera de rango o vacia equivale a desmarcar. */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Inventory|Marcada")
	void SetMarkedSlot(int32 Index);

	UFUNCTION(BlueprintCallable, Category = "Space Mount|Inventory|Marcada")
	void ClearMarkedSlot();

	// --- Barra rapida ------------------------------------------------------
	//
	// Son las primeras HotbarSize casillas del propio inventario, no un array
	// aparte. Asi arrastrar un objeto a la barra es un MoveSlot normal, y no
	// hay dos sitios donde pueda estar la misma pistola.

	/** Cuantas casillas del inventario forman la barra rapida. */
	UFUNCTION(BlueprintPure, Category = "Space Mount|Inventory|Barra rapida")
	int32 GetHotbarSize() const { return HotbarSize; }

	/** Cuantas de las ranuras de la barra estan reservadas a armas. */
	UFUNCTION(BlueprintPure, Category = "Space Mount|Inventario")
	int32 GetWeaponSlots() const { return WeaponSlots; }

	UFUNCTION(BlueprintPure, Category = "Space Mount|Inventario")
	bool IsWeaponSlot(int32 Index) const { return Index >= 0 && Index < WeaponSlots; }

	/** Falso si esa casilla no admite ese item: una ranura de arma con un consumible. */
	UFUNCTION(BlueprintPure, Category = "Space Mount|Inventario")
	bool SlotAcceptsItem(int32 Index, const UItemDataAsset* Item) const;

	UFUNCTION(BlueprintPure, Category = "Space Mount|Inventory|Barra rapida")
	int32 GetSelectedHotbarSlot() const { return SelectedHotbarSlot; }

	/** Selecciona una casilla de la barra. Fuera de rango no hace nada. */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Inventory|Barra rapida")
	void SetSelectedHotbarSlot(int32 Index);

	/** Rueda del raton: +1 a la derecha, -1 a la izquierda. Da la vuelta. */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Inventory|Barra rapida")
	void CycleHotbarSlot(int32 Delta);

	/** Que hay empunado ahora mismo, o nullptr si la casilla esta vacia. */
	UFUNCTION(BlueprintPure, Category = "Space Mount|Inventory|Barra rapida")
	UItemDataAsset* GetSelectedItem() const;

	/** Cantidad de la casilla seleccionada. */
	UFUNCTION(BlueprintPure, Category = "Space Mount|Inventory|Barra rapida")
	int32 GetSelectedQuantity() const;

protected:
	//~ Begin UActorComponent Interface
	virtual void OnRegister() override;
	virtual void BeginPlay() override;
	//~ End UActorComponent Interface

	/**
	 * Numero de casillas del contenedor.
	 *
	 * EditAnywhere y no EditDefaultsOnly: el cofre del taller y el botiquin de
	 * la enfermeria son el mismo Blueprint y guardan cantidades distintas, asi
	 * que la capacidad es del actor colocado, no de la clase. Tres subclases
	 * solo para cambiar un numero serian tres assets que mantener.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Space Mount|Inventory", meta = (ClampMin = "1", UIMin = "1"))
	int32 NumSlots = 40;

	/** Items con los que arranca. Se reparten en BeginPlay respetando MaxStack. */
	UPROPERTY(EditDefaultsOnly, Category = "Space Mount|Inventory")
	TArray<FInventorySlot> StartingItems;

	/** Que actor se genera al tirar algo. Se asigna BP_Pickup_Base en el Blueprint. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Inventory|Tirar")
	TSubclassOf<APickupActorBase> DropPickupClass;

	/** A que distancia por delante del propietario cae lo que se tira, en cm. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Inventory|Tirar", meta = (ClampMin = "50.0", UIMin = "50.0"))
	float DropDistance = 160.0f;

private:

	/** Las primeras 9 casillas son la barra rapida, como en la imagen de referencia. */
	static constexpr int32 HotbarSize = 6;

	/**
	 * Las dos primeras ranuras de la barra son SOLO para armas.
	 *
	 * Antes la barra eran nueve casillas generales y AddItem las llenaba por
	 * orden: recoger chatarra te ocupaba la ranura 0 y el arma acababa en
	 * cualquier sitio. La barra es lo que empunas, y lo unico que se empuna de
	 * verdad son armas, asi que dos plazas reservadas y el resto del acopio a
	 * la mochila.
	 */
	static constexpr int32 WeaponSlots = 2;

	/** Casilla empunada: 0..HotbarSize-1. */
	UPROPERTY(Transient)
	int32 SelectedHotbarSlot = 0;

	/** Casilla marcada por el clic en la rejilla, o INDEX_NONE. */
	UPROPERTY(Transient)
	int32 MarkedSlot = INDEX_NONE;

	/** Estado de runtime. Longitud fija = NumSlots; las vacias tienen Item == nullptr. */
	UPROPERTY(Transient)
	TArray<FInventorySlot> Slots;

	int32 FindFirstEmptySlot() const;

	/**
	 * La casilla vacia donde DEBE caer este item al recogerlo. Un arma busca
	 * primero sus dos plazas; todo lo demas empieza en la mochila, para que
	 * recoger no llene la barra. Solo si no queda nada libre se cae a las
	 * ranuras generales de la barra, porque perder el objeto seria peor.
	 */
	int32 FindFirstEmptySlotFor(const UItemDataAsset* Item) const;

	/** Si Item ya esta en alguna casilla distinta de IgnoreIndex. Para la regla de bUnique. */
	bool HasItemInstance(const UItemDataAsset* Item, int32 IgnoreIndex) const;
};
