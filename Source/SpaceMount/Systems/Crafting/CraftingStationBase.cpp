// Space Mount - Systems/Crafting

#include "Systems/Crafting/CraftingStationBase.h"
#include "Systems/Crafting/CraftingComponent.h"
#include "Core/InteractorComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SphereComponent.h"
#include "GameFramework/Pawn.h"

#define LOCTEXT_NAMESPACE "SpaceMountCraftingStation"

ACraftingStationBase::ACraftingStationBase()
{
	PrimaryActorTick.bCanEverTick = false;
	PrimaryActorTick.bStartWithTickEnabled = false;

	MeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MeshComponent"));
	SetRootComponent(MeshComponent);
	MeshComponent->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	MeshComponent->SetCollisionResponseToAllChannels(ECR_Block);

	InteractionSphere = CreateDefaultSubobject<USphereComponent>(TEXT("InteractionSphere"));
	InteractionSphere->SetupAttachment(MeshComponent);
	// El mismo alcance que un cofre: se usa desde donde lo estas mirando.
	InteractionSphere->SetSphereRadius(320.0f);
	InteractionSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractionSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
	InteractionSphere->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	InteractionSphere->SetGenerateOverlapEvents(true);

	StationID = TEXT("Banco");
	StationName = LOCTEXT("EstacionPorDefecto", "Banco de trabajo");
}

void ACraftingStationBase::BeginPlay()
{
	Super::BeginPlay();

	if (!InteractionSphere->OnComponentBeginOverlap.IsAlreadyBound(this, &ACraftingStationBase::HandleSphereBeginOverlap))
	{
		InteractionSphere->OnComponentBeginOverlap.AddDynamic(this, &ACraftingStationBase::HandleSphereBeginOverlap);
	}
	if (!InteractionSphere->OnComponentEndOverlap.IsAlreadyBound(this, &ACraftingStationBase::HandleSphereEndOverlap))
	{
		InteractionSphere->OnComponentEndOverlap.AddDynamic(this, &ACraftingStationBase::HandleSphereEndOverlap);
	}

	// Un pawn puede estar ya dentro de la esfera cuando el actor aparece.
	TArray<AActor*> YaDentro;
	InteractionSphere->GetOverlappingActors(YaDentro, APawn::StaticClass());
	for (AActor* Actor : YaDentro)
	{
		HandleSphereBeginOverlap(InteractionSphere, Actor, nullptr, 0, false, FHitResult());
	}
}

void ACraftingStationBase::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	for (const TWeakObjectPtr<AActor>& Suscrito : RegisteredInteractors)
	{
		if (AActor* const Actor = Suscrito.Get())
		{
			if (UInteractorComponent* const Interactor = Actor->FindComponentByClass<UInteractorComponent>())
			{
				Interactor->UnregisterInteractable(this);
			}
		}
	}
	RegisteredInteractors.Reset();

	Super::EndPlay(EndPlayReason);
}

bool ACraftingStationBase::CanInteract_Implementation(AActor* Interactor) const
{
	// Sin componente de crafteo no hay nada que abrir: un dron que pase por
	// delante del banco no deberia ver el aviso.
	return Interactor != nullptr && Interactor->FindComponentByClass<UCraftingComponent>() != nullptr;
}

bool ACraftingStationBase::Interact_Implementation(AActor* Interactor)
{
	if (!CanInteract_Implementation(Interactor))
	{
		return false;
	}

	BP_OnOpened(Interactor);
	return true;
}

FText ACraftingStationBase::GetInteractionPrompt_Implementation() const
{
	return FText::Format(LOCTEXT("AvisoEstacion", "Usar {0}"), StationName);
}

void ACraftingStationBase::CloseStation(AActor* Interactor)
{
	BP_OnClosed(Interactor);
}

void ACraftingStationBase::HandleSphereBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (OtherActor == nullptr || OtherActor == this)
	{
		return;
	}

	if (UInteractorComponent* const Interactor = OtherActor->FindComponentByClass<UInteractorComponent>())
	{
		Interactor->RegisterInteractable(this);
		RegisteredInteractors.AddUnique(OtherActor);
	}
}

void ACraftingStationBase::HandleSphereEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	if (OtherActor == nullptr)
	{
		return;
	}

	if (UInteractorComponent* const Interactor = OtherActor->FindComponentByClass<UInteractorComponent>())
	{
		Interactor->UnregisterInteractable(this);
	}

	RegisteredInteractors.Remove(OtherActor);
}

#undef LOCTEXT_NAMESPACE
