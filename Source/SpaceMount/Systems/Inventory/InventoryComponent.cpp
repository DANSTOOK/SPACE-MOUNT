// Space Mount - Systems/Inventory
#include "Systems/Inventory/InventoryComponent.h"
#include "Systems/Inventory/ItemDataAsset.h"
#include "Systems/Inventory/PickupActorBase.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
DEFINE_LOG_CATEGORY_STATIC(LogSpaceMountInventory, Log, All);
UInventoryComponent::UInventoryComponent()
{
	// Regla de arquitectura: el inventario es dirigido por eventos. Nunca tickea.
	PrimaryComponentTick.bCanEverTick = false;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	bWantsInitializeComponent = false;
}
void UInventoryComponent::OnRegister()
{
	Super::OnRegister();
	// Dimensionar aqui y no en BeginPlay: las consultas const (GetAcceptableAmount,
	// IsFull) deben decir la verdad desde que el componente existe, tambien en el editor.
	if (Slots.Num() != FMath::Max(1, NumSlots))
	{
		Slots.SetNum(FMath::Max(1, NumSlots));
	}
}
void UInventoryComponent::BeginPlay()
{
	Super::BeginPlay();
	for (const FInventorySlot& Starting : StartingItems)
	{
		if (!Starting.IsEmpty())
		{
			AddItem(Starting.Item, Starting.Quantity);
		}
	}
}
bool UInventoryComponent::SlotAcceptsItem(int32 Index, const UItemDataAsset* Item) const
{
	if (!Slots.IsValidIndex(Index))
	{
		return false;
	}
	if (Item == nullptr)
	{
		return true;
	}
	// Las dos grandes son de EQUIPO DE MANO: armas y herramientas. El taladro
	// y el pico de mineria se empunan igual que un arma, asi que el dia que
	// entren no hay que tocar nada aqui.
	// Al reves no: un arma puede estar en cualquier casilla de la mochila,
	// que es donde acaba la tercera.
	if (IsWeaponSlot(Index))
	{
		return Item->ItemType == EItemType::Weapon || Item->ItemType == EItemType::Tool;
	}
	return true;
}

int32 UInventoryComponent::FindFirstEmptySlotFor(const UItemDataAsset* Item) const
{
	const bool bEsArma = (Item != nullptr
		&& (Item->ItemType == EItemType::Weapon || Item->ItemType == EItemType::Tool));
	if (bEsArma)
	{
		for (int32 Index = 0; Index < FMath::Min(WeaponSlots, Slots.Num()); ++Index)
		{
			if (Slots[Index].IsEmpty())
			{
				return Index;
			}
		}
	}
	// La mochila: todo lo que se recoge empieza aqui, no en la barra.
	for (int32 Index = HotbarSize; Index < Slots.Num(); ++Index)
	{
		if (Slots[Index].IsEmpty())
		{
			return Index;
		}
	}
	// Ultimo recurso: las ranuras generales de la barra. Llenarlas es peor que
	// dejar el objeto en el suelo solo si hay alternativa, y aqui ya no la hay.
	for (int32 Index = WeaponSlots; Index < FMath::Min(HotbarSize, Slots.Num()); ++Index)
	{
		if (Slots[Index].IsEmpty() && SlotAcceptsItem(Index, Item))
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

int32 UInventoryComponent::FindFirstEmptySlot() const
{
	for (int32 Index = 0; Index < Slots.Num(); ++Index)
	{
		if (Slots[Index].IsEmpty())
		{
			return Index;
		}
	}
	return INDEX_NONE;
}
int32 UInventoryComponent::GetAcceptableAmount(const UItemDataAsset* Item) const
{
	if (Item == nullptr)
	{
		return 0;
	}
	const int32 MaxStack = FMath::Max(1, Item->MaxStack);
	// Un objeto unico ya en la mochila no admite mas; si no esta, cabe exactamente uno.
	if (Item->bUnique)
	{
		for (const FInventorySlot& Slot : Slots)
		{
			if (!Slot.IsEmpty() && Slot.Item == Item)
			{
				return 0;
			}
		}
		for (const FInventorySlot& Slot : Slots)
		{
			if (Slot.IsEmpty())
			{
				return 1;
			}
		}
		return 0;
	}
	int32 Acceptable = 0;
	for (const FInventorySlot& Slot : Slots)
	{
		if (Slot.IsEmpty())
		{
			Acceptable += MaxStack;
		}
		else if (Slot.Item == Item)
		{
			Acceptable += FMath::Max(0, MaxStack - Slot.Quantity);
		}
	}
	return Acceptable;
}
int32 UInventoryComponent::AddItem(UItemDataAsset* Item, int32 Amount)
{
	if (Item == nullptr || Amount <= 0)
	{
		return 0;
	}
	// Defensa: si alguien llama antes de BeginPlay, el array aun no existe.
	if (Slots.Num() == 0)
	{
		Slots.SetNum(FMath::Max(1, NumSlots));
	}
	const int32 MaxStack = FMath::Max(1, Item->MaxStack);
	// Objeto unico (armas, herramientas): entra UNO en toda la mochila, no uno por casilla.
	// Se comprueba contra GetAcceptableAmount para que la recogida parcial del pickup
	// y lo que de verdad acepta el inventario digan siempre lo mismo.
	if (Item->bUnique)
	{
		if (GetAcceptableAmount(Item) <= 0)
		{
			return 0;
		}
		Amount = 1;
	}
	int32 Remaining = Amount;
	// Paso 1: completar stacks parciales que ya existen, para no fragmentar el inventario.
	for (FInventorySlot& Slot : Slots)
	{
		if (Remaining <= 0)
		{
			break;
		}
		if (!Slot.IsEmpty() && Slot.Item == Item && Slot.Quantity < MaxStack)
		{
			const int32 Transfer = FMath::Min(Remaining, MaxStack - Slot.Quantity);
			Slot.Quantity += Transfer;
			Remaining -= Transfer;
		}
	}
	// Paso 2: abrir casillas nuevas con lo que quede.
	int32 PrimeraCasillaNueva = INDEX_NONE;
	while (Remaining > 0)
	{
		const int32 EmptyIndex = FindFirstEmptySlotFor(Item);
		if (EmptyIndex == INDEX_NONE)
		{
			break;
		}
		if (PrimeraCasillaNueva == INDEX_NONE)
		{
			PrimeraCasillaNueva = EmptyIndex;
		}
		const int32 Transfer = FMath::Min(Remaining, MaxStack);
		Slots[EmptyIndex].Item = Item;
		Slots[EmptyIndex].Quantity = Transfer;
		Remaining -= Transfer;
	}
	const int32 AddedAmount = Amount - Remaining;
	if (AddedAmount > 0)
	{
		OnItemAdded.Broadcast(Item, AddedAmount);
		OnInventoryUpdated.Broadcast();
	}

	// Tu primera arma se queda empunyada sola.
	//
	// Sin esto hay que adivinar en que ranura ha caido y pulsar su numero antes
	// de poder apuntar. Medido en PIE: recoges el kit de parches (ranura 0) y
	// luego la pistola (ranura 1); la ranura elegida sigue siendo la 0, asi que
	// el clic derecho llama a TryDraw con un botiquin en la mano y no pasa
	// absolutamente nada. Eso es lo que se veia como "disparar no funciona".
	//
	// La regla es "no llevas arma", no "no llevas nada": con un consumible en
	// la mano, recoger tu primera pistola tiene que ponertela. Si ya llevabas
	// un arma no se toca, porque cambiarte el arma de la mano al pasar por
	// encima de otra seria peor que el problema que resuelve.
	if (AddedAmount > 0 && Item->ItemType == EItemType::Weapon
		&& PrimeraCasillaNueva != INDEX_NONE && PrimeraCasillaNueva < HotbarSize
		&& Slots.IsValidIndex(SelectedHotbarSlot))
	{
		const UItemDataAsset* EnLaMano = Slots[SelectedHotbarSlot].Item;
		if (EnLaMano == nullptr || EnLaMano->ItemType != EItemType::Weapon)
		{
			SetSelectedHotbarSlot(PrimeraCasillaNueva);
		}
	}
	return AddedAmount;
}
int32 UInventoryComponent::RemoveItem(UItemDataAsset* Item, int32 Amount)
{
	if (Item == nullptr || Amount <= 0)
	{
		return 0;
	}
	int32 Remaining = Amount;
	// De menor a mayor: consolida el inventario en vez de dejar restos sueltos.
	TArray<int32> Candidates;
	Candidates.Reserve(Slots.Num());
	for (int32 Index = 0; Index < Slots.Num(); ++Index)
	{
		if (!Slots[Index].IsEmpty() && Slots[Index].Item == Item)
		{
			Candidates.Add(Index);
		}
	}
	Candidates.Sort([this](int32 A, int32 B)
	{
		return Slots[A].Quantity < Slots[B].Quantity;
	});
	for (const int32 Index : Candidates)
	{
		if (Remaining <= 0)
		{
			break;
		}
		const int32 Transfer = FMath::Min(Remaining, Slots[Index].Quantity);
		Slots[Index].Quantity -= Transfer;
		Remaining -= Transfer;
		if (Slots[Index].Quantity <= 0)
		{
			Slots[Index].Clear();
		}
	}
	const int32 RemovedAmount = Amount - Remaining;
	if (RemovedAmount > 0)
	{
		OnItemRemoved.Broadcast(Item, RemovedAmount);
		OnInventoryUpdated.Broadcast();
	}
	return RemovedAmount;
}
int32 UInventoryComponent::RemoveItemByID(FName ItemID, int32 Amount)
{
	if (ItemID.IsNone() || Amount <= 0)
	{
		return 0;
	}
	// Resuelve el ID al asset concreto y reutiliza la ruta principal.
	for (const FInventorySlot& Slot : Slots)
	{
		if (!Slot.IsEmpty() && Slot.Item->ItemID == ItemID)
		{
			return RemoveItem(Slot.Item, Amount);
		}
	}
	return 0;
}
bool UInventoryComponent::DropSlot(int32 SlotIndex, FInventorySlot& OutRemoved)
{
	if (!Slots.IsValidIndex(SlotIndex) || Slots[SlotIndex].IsEmpty())
	{
		OutRemoved = FInventorySlot();
		return false;
	}
	OutRemoved = Slots[SlotIndex];
	Slots[SlotIndex].Clear();
	OnItemRemoved.Broadcast(OutRemoved.Item, OutRemoved.Quantity);
	OnInventoryUpdated.Broadcast();
	return true;
}
bool UInventoryComponent::TakeFromSlot(int32 SlotIndex, int32 Amount, FInventorySlot& OutRemoved)
{
	OutRemoved = FInventorySlot();

	if (!Slots.IsValidIndex(SlotIndex) || Slots[SlotIndex].IsEmpty() || Amount <= 0)
	{
		return false;
	}

	FInventorySlot& Slot = Slots[SlotIndex];
	const int32 Taken = FMath::Min(Amount, Slot.Quantity);

	OutRemoved.Item = Slot.Item;
	OutRemoved.Quantity = Taken;

	Slot.Quantity -= Taken;
	if (Slot.Quantity <= 0)
	{
		Slot.Clear();
	}

	OnItemRemoved.Broadcast(OutRemoved.Item, Taken);
	OnInventoryUpdated.Broadcast();

	return true;
}

int32 UInventoryComponent::SplitSlot(int32 SlotIndex, int32 Amount)
{
	// Partir toda la pila, o nada, no parte nada: dejaria una casilla vacia y otra igual.
	if (!Slots.IsValidIndex(SlotIndex) || Slots[SlotIndex].IsEmpty())
	{
		return INDEX_NONE;
	}

	if (Amount <= 0 || Amount >= Slots[SlotIndex].Quantity)
	{
		return INDEX_NONE;
	}

	const int32 TargetIndex = FindFirstEmptySlot();
	if (TargetIndex == INDEX_NONE)
	{
		return INDEX_NONE;
	}

	Slots[TargetIndex].Item = Slots[SlotIndex].Item;
	Slots[TargetIndex].Quantity = Amount;
	Slots[SlotIndex].Quantity -= Amount;

	OnInventoryUpdated.Broadcast();

	return TargetIndex;
}

bool UInventoryComponent::MoveSlot(int32 FromIndex, int32 ToIndex)
{
	if (FromIndex == ToIndex)
	{
		return false;
	}

	if (!Slots.IsValidIndex(FromIndex) || !Slots.IsValidIndex(ToIndex) || Slots[FromIndex].IsEmpty())
	{
		return false;
	}

	// Una ranura de arma no acepta un consumible, y mover es tambien
	// intercambiar: hay que mirar los dos sentidos o el intercambio colaria por
	// la puerta de atras lo que el movimiento directo rechaza.
	if (!SlotAcceptsItem(ToIndex, Slots[FromIndex].Item)
		|| (!Slots[ToIndex].IsEmpty() && !SlotAcceptsItem(FromIndex, Slots[ToIndex].Item)))
	{
		return false;
	}

	FInventorySlot& From = Slots[FromIndex];
	FInventorySlot& To = Slots[ToIndex];

	// Mismo item y sitio en la pila de destino: fusionar lo que quepa.
	if (!To.IsEmpty() && To.Item == From.Item)
	{
		const int32 MaxStack = FMath::Max(1, From.Item->MaxStack);
		const int32 Space = FMath::Max(0, MaxStack - To.Quantity);

		if (Space <= 0)
		{
			// Destino lleno: intercambiarlas seria sorprendente, mejor no hacer nada.
			return false;
		}

		const int32 Transfer = FMath::Min(Space, From.Quantity);
		To.Quantity += Transfer;
		From.Quantity -= Transfer;

		if (From.Quantity <= 0)
		{
			From.Clear();
		}

		OnInventoryUpdated.Broadcast();
		return true;
	}

	// Distinto item, o destino vacio: intercambio directo.
	const FInventorySlot Temp = To;
	To = From;
	From = Temp;

	OnInventoryUpdated.Broadcast();
	return true;
}

int32 UInventoryComponent::GetItemCount(FName ItemID) const
{
	if (ItemID.IsNone())
	{
		return 0;
	}
	int32 Total = 0;
	for (const FInventorySlot& Slot : Slots)
	{
		if (!Slot.IsEmpty() && Slot.Item->ItemID == ItemID)
		{
			Total += Slot.Quantity;
		}
	}
	return Total;
}
bool UInventoryComponent::HasItem(FName ItemID, int32 Amount) const
{
	return GetItemCount(ItemID) >= FMath::Max(1, Amount);
}
bool UInventoryComponent::IsFull() const
{
	return FindFirstEmptySlot() == INDEX_NONE;
}
float UInventoryComponent::GetTotalWeight() const
{
	float Total = 0.0f;
	for (const FInventorySlot& Slot : Slots)
	{
		if (!Slot.IsEmpty())
		{
			Total += Slot.Item->WeightPerUnit * static_cast<float>(Slot.Quantity);
		}
	}
	return Total;
}
void UInventoryComponent::DebugLogInventory() const
{
	UE_LOG(LogSpaceMountInventory, Log, TEXT("--- Inventario de %s (%d casillas, %.2f kg) ---"),
		*GetNameSafe(GetOwner()), Slots.Num(), GetTotalWeight());
	for (int32 Index = 0; Index < Slots.Num(); ++Index)
	{
		if (!Slots[Index].IsEmpty())
		{
			UE_LOG(LogSpaceMountInventory, Log, TEXT("  [%02d] %s x%d"),
				Index, *Slots[Index].Item->ItemID.ToString(), Slots[Index].Quantity);
		}
	}
}

// ---------------------------------------------------------------------------
// Transferencia entre inventarios: cofres, cajas y estaciones
// ---------------------------------------------------------------------------

int32 UInventoryComponent::TransferSlotTo(UInventoryComponent* Target, int32 SlotIndex, int32 Amount)
{
	if (Target == nullptr || Target == this || !Slots.IsValidIndex(SlotIndex) || Slots[SlotIndex].IsEmpty())
	{
		return 0;
	}

	FInventorySlot& Source = Slots[SlotIndex];
	// Amount < 0 significa "la pila entera", que es lo normal al hacer clic en un cofre.
	const int32 Wanted = (Amount < 0) ? Source.Quantity : FMath::Min(Amount, Source.Quantity);
	if (Wanted <= 0)
	{
		return 0;
	}

	// Se pregunta antes de quitar: si el destino solo acepta parte, el resto
	// debe quedarse donde estaba y no evaporarse por el camino.
	UItemDataAsset* Item = Source.Item;
	const int32 Moved = Target->AddItem(Item, Wanted);
	if (Moved <= 0)
	{
		return 0;
	}

	Source.Quantity -= Moved;
	if (Source.Quantity <= 0)
	{
		Source.Clear();
	}

	OnItemRemoved.Broadcast(Item, Moved);
	OnInventoryUpdated.Broadcast();
	return Moved;
}

int32 UInventoryComponent::TransferAllTo(UInventoryComponent* Target)
{
	if (Target == nullptr || Target == this)
	{
		return 0;
	}

	int32 Total = 0;
	for (int32 Index = 0; Index < Slots.Num(); ++Index)
	{
		if (!Slots[Index].IsEmpty())
		{
			Total += TransferSlotTo(Target, Index, -1);
		}
	}
	return Total;
}

// ---------------------------------------------------------------------------
// Barra rapida: las primeras HotbarSize casillas del propio inventario
// ---------------------------------------------------------------------------

void UInventoryComponent::SetSelectedHotbarSlot(int32 Index)
{
	const int32 Limit = FMath::Min(HotbarSize, Slots.Num());
	if (Limit <= 0 || Index < 0 || Index >= Limit || Index == SelectedHotbarSlot)
	{
		return;
	}

	SelectedHotbarSlot = Index;
	OnHotbarSelectionChanged.Broadcast(SelectedHotbarSlot, GetSelectedItem());
}

void UInventoryComponent::CycleHotbarSlot(int32 Delta)
{
	const int32 Limit = FMath::Min(HotbarSize, Slots.Num());
	if (Limit <= 0 || Delta == 0)
	{
		return;
	}

	// Modulo con correccion de signo: en C++ -1 % 9 da -1, no 8.
	const int32 Next = ((SelectedHotbarSlot + Delta) % Limit + Limit) % Limit;
	SetSelectedHotbarSlot(Next);
}

UItemDataAsset* UInventoryComponent::GetSelectedItem() const
{
	return Slots.IsValidIndex(SelectedHotbarSlot) ? Slots[SelectedHotbarSlot].Item : nullptr;
}

int32 UInventoryComponent::GetSelectedQuantity() const
{
	return Slots.IsValidIndex(SelectedHotbarSlot) ? Slots[SelectedHotbarSlot].Quantity : 0;
}

APickupActorBase* UInventoryComponent::DropSlotToWorld(int32 SlotIndex)
{
	if (!Slots.IsValidIndex(SlotIndex) || Slots[SlotIndex].IsEmpty())
	{
		return nullptr;
	}

	AActor* Owner = GetOwner();
	UWorld* World = GetWorld();
	if (Owner == nullptr || World == nullptr || DropPickupClass == nullptr)
	{
		// Sin clase de pickup no hay donde dejarlo: mejor no tocar la casilla
		// que vaciarla y perder el objeto.
		UE_LOG(LogSpaceMountInventory, Warning,
			TEXT("DropSlotToWorld: falta DropPickupClass en %s, la casilla %d se queda como esta."),
			*GetNameSafe(Owner), SlotIndex);
		return nullptr;
	}

	// Se mira lo que hay ANTES de vaciar, para poder dar marcha atras si el
	// actor no llega a generarse.
	UItemDataAsset* const Item = Slots[SlotIndex].Item;
	const int32 Quantity = Slots[SlotIndex].Quantity;

	const FVector Origin = Owner->GetActorLocation();
	const FVector Destino = Origin + Owner->GetActorForwardVector() * DropDistance;

	FActorSpawnParameters Params;
	Params.Owner = Owner;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	APickupActorBase* Pickup = World->SpawnActor<APickupActorBase>(
		DropPickupClass, FTransform(Owner->GetActorRotation(), Destino), Params);
	if (Pickup == nullptr)
	{
		return nullptr;
	}

	Pickup->InitializePickup(Item, Quantity);

	Slots[SlotIndex].Clear();
	OnItemRemoved.Broadcast(Item, Quantity);
	OnInventoryUpdated.Broadcast();
	return Pickup;
}

// ---------------------------------------------------------------------------
// Traspaso a una casilla concreta y casilla marcada
// ---------------------------------------------------------------------------

bool UInventoryComponent::HasItemInstance(const UItemDataAsset* Item, int32 IgnoreIndex) const
{
	if (Item == nullptr)
	{
		return false;
	}

	for (int32 Index = 0; Index < Slots.Num(); ++Index)
	{
		if (Index != IgnoreIndex && !Slots[Index].IsEmpty() && Slots[Index].Item == Item)
		{
			return true;
		}
	}
	return false;
}

int32 UInventoryComponent::TransferSlotToIndex(UInventoryComponent* Target, int32 SlotIndex, int32 TargetIndex, int32 Amount)
{
	if (Target == nullptr || Target == this || !Slots.IsValidIndex(SlotIndex) || Slots[SlotIndex].IsEmpty())
	{
		return 0;
	}

	// Sin casilla concreta valida se cae al reparto normal, que es lo que hacen
	// "coger todo" y los botones: asi el que llama no tiene dos caminos.
	if (!Target->Slots.IsValidIndex(TargetIndex))
	{
		return TransferSlotTo(Target, SlotIndex, Amount);
	}

	FInventorySlot& Source = Slots[SlotIndex];
	FInventorySlot& Dest = Target->Slots[TargetIndex];

	UItemDataAsset* const Item = Source.Item;
	if (Item == nullptr)
	{
		return 0;
	}

	if (!Target->SlotAcceptsItem(TargetIndex, Item))
	{
		return 0;
	}

	const int32 MaxStack = FMath::Max(1, Item->MaxStack);
	const int32 Wanted = (Amount < 0) ? Source.Quantity : FMath::Min(Amount, Source.Quantity);
	if (Wanted <= 0)
	{
		return 0;
	}

	// Distinto item en el destino: intercambio. Solo con la pila entera, porque
	// media pila intercambiada no significa nada.
	if (!Dest.IsEmpty() && Dest.Item != Item)
	{
		if (Wanted < Source.Quantity)
		{
			return 0;
		}
		// Ninguno de los dos puede acabar duplicado si es unico.
		if (Item->bUnique && Target->HasItemInstance(Item, TargetIndex))
		{
			return 0;
		}
		if (Dest.Item->bUnique && HasItemInstance(Dest.Item, SlotIndex))
		{
			return 0;
		}

		// El que viene de vuelta tiene que caber en la casilla de origen.
		if (!SlotAcceptsItem(SlotIndex, Dest.Item))
		{
			return 0;
		}

		UItemDataAsset* const Entrante = Dest.Item;
		const int32 CantidadEntrante = Dest.Quantity;
		const int32 CantidadSaliente = Source.Quantity;

		const FInventorySlot Temp = Dest;
		Dest = Source;
		Source = Temp;

		Target->OnItemRemoved.Broadcast(Entrante, CantidadEntrante);
		Target->OnItemAdded.Broadcast(Item, CantidadSaliente);
		Target->OnInventoryUpdated.Broadcast();
		OnItemRemoved.Broadcast(Item, CantidadSaliente);
		OnItemAdded.Broadcast(Entrante, CantidadEntrante);
		OnInventoryUpdated.Broadcast();
		return CantidadSaliente;
	}

	int32 Moved = 0;

	if (!Dest.IsEmpty())
	{
		// Misma pila: apilar lo que quepa y dejar el sobrante en origen.
		Moved = FMath::Min(Wanted, FMath::Max(0, MaxStack - Dest.Quantity));
		if (Moved <= 0)
		{
			return 0;
		}
		Dest.Quantity += Moved;
	}
	else
	{
		if (Item->bUnique && Target->HasItemInstance(Item, INDEX_NONE))
		{
			return 0;
		}
		Moved = Item->bUnique ? 1 : FMath::Min(Wanted, MaxStack);
		Dest.Item = Item;
		Dest.Quantity = Moved;
	}

	Source.Quantity -= Moved;
	if (Source.Quantity <= 0)
	{
		Source.Clear();
	}

	Target->OnItemAdded.Broadcast(Item, Moved);
	Target->OnInventoryUpdated.Broadcast();
	OnItemRemoved.Broadcast(Item, Moved);
	OnInventoryUpdated.Broadcast();
	return Moved;
}

int32 UInventoryComponent::GetMarkedSlot() const
{
	// Una casilla que se vacio deja de estar marcada sola: asi nadie tiene que
	// acordarse de desmarcar despues de cada traspaso.
	if (!Slots.IsValidIndex(MarkedSlot) || Slots[MarkedSlot].IsEmpty())
	{
		return INDEX_NONE;
	}
	return MarkedSlot;
}

void UInventoryComponent::SetMarkedSlot(int32 Index)
{
	const int32 Wanted = (Slots.IsValidIndex(Index) && !Slots[Index].IsEmpty()) ? Index : INDEX_NONE;
	if (Wanted == MarkedSlot)
	{
		return;
	}

	MarkedSlot = Wanted;
	OnInventoryUpdated.Broadcast();
}

void UInventoryComponent::ClearMarkedSlot()
{
	if (MarkedSlot == INDEX_NONE)
	{
		return;
	}

	MarkedSlot = INDEX_NONE;
	OnInventoryUpdated.Broadcast();
}

void UInventoryComponent::RestoreSlots(const TArray<FInventorySlot>& NewSlots)
{
	// El tamano lo manda la mochila de ahora, no el guardado: si NumSlots
	// cambiara, una partida vieja no puede dejar el array con otra longitud y
	// romper a la rejilla, que recorre GetSlots() y pinta una celda por casilla.
	const int32 Capacidad = Slots.Num();
	for (int32 i = 0; i < Capacidad; ++i)
	{
		Slots[i] = NewSlots.IsValidIndex(i) ? NewSlots[i] : FInventorySlot();
	}

	// Lo que no quepa se pierde, y es mejor que lo contrario: meterlo donde sea
	// dejaria la mochila con mas de lo que su capacidad permite.
	ClearMarkedSlot();
	OnInventoryUpdated.Broadcast();
}
