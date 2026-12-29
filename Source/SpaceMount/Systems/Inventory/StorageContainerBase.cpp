// Space Mount - Systems/Inventory

#include "Systems/Inventory/StorageContainerBase.h"
#include "Systems/Inventory/InventoryComponent.h"
#include "Systems/Inventory/ItemDataAsset.h"
#include "Core/InteractorComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SphereComponent.h"
#include "GameFramework/Pawn.h"

#define LOCTEXT_NAMESPACE "SpaceMountContainer"

AStorageContainerBase::AStorageContainerBase()
{
	// Regla de arquitectura: reacciona a overlaps y a la UI, nunca tickea.
	PrimaryActorTick.bCanEverTick = false;
	PrimaryActorTick.bStartWithTickEnabled = false;

	MeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MeshComponent"));
	SetRootComponent(MeshComponent);
	MeshComponent->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	MeshComponent->SetCollisionResponseToAllChannels(ECR_Block);

	InteractionSphere = CreateDefaultSubobject<USphereComponent>(TEXT("InteractionSphere"));
	InteractionSphere->SetupAttachment(MeshComponent);
	// Mas alcance que un pickup: un cofre se abre desde donde lo estas mirando,
	// no solo pegado a el (ver ViewDotThreshold en UInteractorComponent).
	InteractionSphere->SetSphereRadius(320.0f);
	InteractionSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractionSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
	InteractionSphere->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	InteractionSphere->SetGenerateOverlapEvents(true);

	// El cofre tiene inventario propio, igual que el jugador: el mismo componente,
	// las mismas reglas de apilado. No hay un "inventario de cofre" aparte.
	Inventory = CreateDefaultSubobject<UInventoryComponent>(TEXT("Inventory"));

	ContainerName = LOCTEXT("ContainerDefault", "Contenedor");
}

void AStorageContainerBase::BeginPlay()
{
	Super::BeginPlay();

	RollLoot();

	InteractionSphere->OnComponentBeginOverlap.AddDynamic(this, &AStorageContainerBase::HandleSphereBeginOverlap);
	InteractionSphere->OnComponentEndOverlap.AddDynamic(this, &AStorageContainerBase::HandleSphereEndOverlap);

	// Un pawn puede estar ya dentro de la esfera cuando el actor aparece.
	TArray<AActor*> AlreadyOverlapping;
	InteractionSphere->GetOverlappingActors(AlreadyOverlapping, APawn::StaticClass());
	for (AActor* Actor : AlreadyOverlapping)
	{
		HandleSphereBeginOverlap(InteractionSphere, Actor, nullptr, 0, false, FHitResult());
	}
}

void AStorageContainerBase::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	for (const TWeakObjectPtr<AActor>& InteractorActor : RegisteredInteractors)
	{
		if (AActor* Actor = InteractorActor.Get())
		{
			if (UInteractorComponent* Interactor = Actor->FindComponentByClass<UInteractorComponent>())
			{
				Interactor->UnregisterInteractable(this);
			}
		}
	}
	RegisteredInteractors.Reset();

	Super::EndPlay(EndPlayReason);
}

void AStorageContainerBase::RollLoot()
{
	if (Inventory == nullptr || LootTable.Num() == 0)
	{
		return;
	}

	// Con semilla fija, un cofre concreto da siempre lo mismo entre partidas;
	// con 0, cada apertura del nivel lo cambia.
	FRandomStream Stream(LootSeed != 0 ? LootSeed : FMath::Rand());

	for (const FContainerLootEntry& Entry : LootTable)
	{
		if (Entry.Item == nullptr)
		{
			continue;
		}

		if (Entry.Chance < 1.0f && Stream.FRand() > Entry.Chance)
		{
			continue;
		}

		const int32 Min = FMath::Max(1, Entry.MinQuantity);
		const int32 Max = FMath::Max(Min, Entry.MaxQuantity);
		const int32 Amount = Stream.RandRange(Min, Max);

		Inventory->AddItem(Entry.Item, Amount);
	}
}

UInventoryComponent* AStorageContainerBase::GetInventoryOf(AActor* Actor)
{
	return Actor != nullptr ? Actor->FindComponentByClass<UInventoryComponent>() : nullptr;
}

bool AStorageContainerBase::IsEmpty() const
{
	if (Inventory == nullptr)
	{
		return true;
	}

	for (const FInventorySlot& Slot : Inventory->GetSlots())
	{
		if (!Slot.IsEmpty())
		{
			return false;
		}
	}
	return true;
}

bool AStorageContainerBase::CanInteract_Implementation(AActor* Interactor) const
{
	if (Interactor == nullptr || Inventory == nullptr)
	{
		return false;
	}

	if (GetInventoryOf(const_cast<AActor*>(Interactor)) == nullptr)
	{
		return false;
	}

	// Un cofre vacio deja de ofrecerse, para que el aviso no estorbe al pasar.
	return bHideWhenEmpty ? !IsEmpty() : true;
}

FText AStorageContainerBase::GetInteractionPrompt_Implementation() const
{
	const FText Name = ContainerName.IsEmpty()
		? LOCTEXT("ContainerGeneric", "contenedor")
		: ContainerName;

	if (IsEmpty())
	{
		// Vacio no es inservible: sigue siendo donde guardar cosas.
		return FText::Format(LOCTEXT("ContainerEmpty", "Guardar en {0}"), Name);
	}

	return FText::Format(LOCTEXT("ContainerOpen", "Abrir {0}"), Name);
}

bool AStorageContainerBase::Interact_Implementation(AActor* Interactor)
{
	if (!CanInteract_Implementation(Interactor))
	{
		return false;
	}

	// El C++ no abre widgets: avisa y el Blueprint decide que ensenar.
	BP_OnOpened(Interactor);
	return true;
}

int32 AStorageContainerBase::TakeSlot(AActor* Taker, int32 SlotIndex, int32 Amount)
{
	UInventoryComponent* TakerInventory = GetInventoryOf(Taker);
	if (Inventory == nullptr || TakerInventory == nullptr)
	{
		return 0;
	}

	const int32 Moved = Inventory->TransferSlotTo(TakerInventory, SlotIndex, Amount);

	if (Moved > 0 && IsEmpty())
	{
		BP_OnEmptied();
	}
	return Moved;
}

int32 AStorageContainerBase::TakeAll(AActor* Taker)
{
	UInventoryComponent* TakerInventory = GetInventoryOf(Taker);
	if (Inventory == nullptr || TakerInventory == nullptr)
	{
		return 0;
	}

	const int32 Moved = Inventory->TransferAllTo(TakerInventory);

	if (Moved > 0 && IsEmpty())
	{
		BP_OnEmptied();
	}
	return Moved;
}

int32 AStorageContainerBase::StoreSlot(AActor* Storer, int32 SlotIndex, int32 Amount)
{
	UInventoryComponent* StorerInventory = GetInventoryOf(Storer);
	if (Inventory == nullptr || StorerInventory == nullptr)
	{
		return 0;
	}

	// Al reves que TakeSlot: del jugador al cofre.
	return StorerInventory->TransferSlotTo(Inventory, SlotIndex, Amount);
}

void AStorageContainerBase::CloseContainer(AActor* Interactor)
{
	BP_OnClosed(Interactor);

	// Si se vacio mientras estaba abierto, hay que refrescar el aviso: el
	// interactor guarda el texto de la ultima vez que cambio de objetivo.
	if (Interactor != nullptr)
	{
		if (UInteractorComponent* InteractorComp = Interactor->FindComponentByClass<UInteractorComponent>())
		{
			if (bHideWhenEmpty && IsEmpty())
			{
				InteractorComp->UnregisterInteractable(this);
			}
			else
			{
				InteractorComp->RegisterInteractable(this);
			}
		}
	}
}

void AStorageContainerBase::HandleSphereBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (OtherActor == nullptr || OtherActor == this)
	{
		return;
	}

	if (UInteractorComponent* Interactor = OtherActor->FindComponentByClass<UInteractorComponent>())
	{
		Interactor->RegisterInteractable(this);
		RegisteredInteractors.AddUnique(OtherActor);
	}
}

void AStorageContainerBase::HandleSphereEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	if (OtherActor == nullptr)
	{
		return;
	}

	if (UInteractorComponent* Interactor = OtherActor->FindComponentByClass<UInteractorComponent>())
	{
		Interactor->UnregisterInteractable(this);
	}

	RegisteredInteractors.Remove(OtherActor);
}

#undef LOCTEXT_NAMESPACE
