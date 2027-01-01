// Space Mount - Systems/Inventory

#include "Systems/Inventory/PickupActorBase.h"
#include "Systems/Inventory/ItemDataAsset.h"
#include "Systems/Inventory/InventoryComponent.h"
#include "Core/InteractorComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Components/SphereComponent.h"
#include "GameFramework/Pawn.h"

#define LOCTEXT_NAMESPACE "SpaceMountPickup"

APickupActorBase::APickupActorBase()
{
	// Regla de arquitectura: los pickups reaccionan a overlaps, no tickean.
	PrimaryActorTick.bCanEverTick = false;
	PrimaryActorTick.bStartWithTickEnabled = false;

	MeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MeshComponent"));
	SetRootComponent(MeshComponent);
	MeshComponent->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	MeshComponent->SetCollisionResponseToAllChannels(ECR_Ignore);
	MeshComponent->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

	InteractionSphere = CreateDefaultSubobject<USphereComponent>(TEXT("InteractionSphere"));
	InteractionSphere->SetupAttachment(MeshComponent);
	InteractionSphere->SetSphereRadius(180.0f);
	InteractionSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractionSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
	InteractionSphere->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	InteractionSphere->SetGenerateOverlapEvents(true);
}

void APickupActorBase::OnConstruction(const FTransform& Transformada)
{
	Super::OnConstruction(Transformada);
	ApplyItemVisuals();
}

void APickupActorBase::BeginPlay()
{
	Super::BeginPlay();

	ApplyItemVisuals();

	InteractionSphere->OnComponentBeginOverlap.AddDynamic(this, &APickupActorBase::HandleSphereBeginOverlap);
	InteractionSphere->OnComponentEndOverlap.AddDynamic(this, &APickupActorBase::HandleSphereEndOverlap);

	// Un pawn puede estar ya dentro de la esfera cuando el actor aparece.
	TArray<AActor*> AlreadyOverlapping;
	InteractionSphere->GetOverlappingActors(AlreadyOverlapping, APawn::StaticClass());
	for (AActor* Actor : AlreadyOverlapping)
	{
		HandleSphereBeginOverlap(InteractionSphere, Actor, nullptr, 0, false, FHitResult());
	}
}

void APickupActorBase::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// Sin esto, la UI del jugador se quedaria con un prompt apuntando a un actor muerto.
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

void APickupActorBase::InitializePickup(UItemDataAsset* InItemData, int32 InQuantity)
{
	ItemData = InItemData;
	Quantity = FMath::Max(1, InQuantity);
	ApplyItemVisuals();
	BP_OnQuantityChanged(Quantity);
}

bool APickupActorBase::CanInteract_Implementation(AActor* Interactor) const
{
	if (Interactor == nullptr || ItemData == nullptr || Quantity <= 0)
	{
		return false;
	}

	const UInventoryComponent* Inventory = Interactor->FindComponentByClass<UInventoryComponent>();
	if (Inventory == nullptr)
	{
		return false;
	}

	const int32 Acceptable = Inventory->GetAcceptableAmount(ItemData);

	// Sin recogida parcial, exigimos que quepa el stack entero.
	return bAllowPartialPickup ? (Acceptable > 0) : (Acceptable >= Quantity);
}

FText APickupActorBase::GetInteractionPrompt_Implementation() const
{
	if (ItemData == nullptr)
	{
		return LOCTEXT("PickupGeneric", "Recoger");
	}

	const FText ItemName = ItemData->DisplayName.IsEmpty()
		? FText::FromName(ItemData->ItemID)
		: ItemData->DisplayName;

	if (Quantity > 1)
	{
		return FText::Format(LOCTEXT("PickupStack", "Recoger {0} x{1}"), ItemName, FText::AsNumber(Quantity));
	}

	return FText::Format(LOCTEXT("PickupSingle", "Recoger {0}"), ItemName);
}

bool APickupActorBase::Interact_Implementation(AActor* Interactor)
{
	if (!CanInteract_Implementation(Interactor))
	{
		return false;
	}

	UInventoryComponent* Inventory = Interactor->FindComponentByClass<UInventoryComponent>();
	const int32 AmountTaken = Inventory->AddItem(ItemData, Quantity);

	if (AmountTaken <= 0)
	{
		return false;
	}

	Quantity -= AmountTaken;
	BP_OnPickedUp(Interactor, AmountTaken);

	if (Quantity <= 0)
	{
		// EndPlay se encarga de darnos de baja en los interactores.
		Destroy();
	}
	else
	{
		// Quedo resto en el suelo: refresca el prompt con la nueva cantidad.
		BP_OnQuantityChanged(Quantity);

		if (UInteractorComponent* InteractorComp = Interactor->FindComponentByClass<UInteractorComponent>())
		{
			InteractorComp->RegisterInteractable(this);
		}
	}

	return true;
}

void APickupActorBase::HandleSphereBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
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

void APickupActorBase::HandleSphereEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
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

void APickupActorBase::ApplyItemVisuals()
{
	if (ItemData == nullptr || MeshComponent == nullptr)
	{
		return;
	}

	// Carga sincrona a proposito. Son soft refs para no cargar el catalogo
	// entero al arrancar, pero cuando el pickup ya existe su aspecto hace
	// falta en ese mismo fotograma, no un rato despues.
	if (!ItemData->WorldMesh.IsNull())
	{
		if (UStaticMesh* const Mesh = ItemData->WorldMesh.LoadSynchronous())
		{
			MeshComponent->SetStaticMesh(Mesh);
		}
	}

	// El tamano va con la malla, no aparte: cambiar la malla sin el tamano es
	// justo lo que sacaba la pistola del tamano de un cubo de un metro.
	MeshComponent->SetRelativeScale3D(FVector(ItemData->WorldScale));

	if (!ItemData->WorldMaterial.IsNull())
	{
		if (UMaterialInterface* const Material = ItemData->WorldMaterial.LoadSynchronous())
		{
			// Todas las ranuras: una malla puede traer varias, y las que no se
			// pintan se quedan con el cuadriculado por defecto del motor.
			const int32 Slots = FMath::Max(1, MeshComponent->GetNumMaterials());
			for (int32 Index = 0; Index < Slots; ++Index)
			{
				MeshComponent->SetMaterial(Index, Material);
			}
		}
	}
}

#undef LOCTEXT_NAMESPACE
