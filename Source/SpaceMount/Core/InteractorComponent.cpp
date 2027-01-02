// Space Mount - Core

#include "Core/InteractorComponent.h"
#include "Core/InteractableInterface.h"
#include "GameFramework/Actor.h"

UInteractorComponent::UInteractorComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UInteractorComponent::RegisterInteractable(AActor* Interactable)
{
	if (Interactable == nullptr || !Interactable->Implements<UInteractableInterface>())
	{
		return;
	}

	Candidates.AddUnique(Interactable);
	PruneAndBroadcast();
}

void UInteractorComponent::UnregisterInteractable(AActor* Interactable)
{
	if (Interactable == nullptr)
	{
		return;
	}

	Candidates.Remove(Interactable);
	PruneAndBroadcast();
}

AActor* UInteractorComponent::GetBestInteractable() const
{
	const AActor* Owner = GetOwner();
	if (Owner == nullptr)
	{
		return nullptr;
	}

	// Punto de vista, no posicion del actor: con la camara en tercera persona el
	// cuerpo mira hacia donde te mueves, no hacia donde apuntas. GetActorEyesViewPoint
	// es virtual y en un peon poseido devuelve ya la rotacion del controlador.
	FVector EyeLocation;
	FRotator EyeRotation;
	Owner->GetActorEyesViewPoint(EyeLocation, EyeRotation);
	const FVector ViewDirection = EyeRotation.Vector();

	const float NearDistanceSq = AlwaysReachDistance * AlwaysReachDistance;

	AActor* Best = nullptr;
	int32 BestCategoria = -1;
	float BestPuntuacion = -TNumericLimits<float>::Max();

	for (const TWeakObjectPtr<AActor>& Candidate : Candidates)
	{
		AActor* Actor = Candidate.Get();
		if (Actor == nullptr || Actor->IsActorBeingDestroyed())
		{
			continue;
		}

		// Respeta el veto del propio interactuable (inventario lleno, puerta cerrada...).
		if (!IInteractableInterface::Execute_CanInteract(Actor, GetOwner()))
		{
			continue;
		}

		const FVector ToTarget = Actor->GetActorLocation() - EyeLocation;
		const float DistanceSq = ToTarget.SizeSquared();

		const float Dot = FVector::DotProduct(ViewDirection, ToTarget.GetSafeNormal());
		const bool bLookedAt = (Dot >= ViewDotThreshold);
		const bool bCerca = (DistanceSq <= NearDistanceSq);
		if (!bLookedAt && !bCerca)
		{
			continue;
		}

		// Con tres montones amontonados los tres caian dentro de
		// AlwaysReachDistance, asi que los tres eran "preferidos" y el desempate
		// acababa siendo la DISTANCIA: el aviso se quedaba clavado en el mas
		// cercano mirases donde mirases. Ahora, entre los que miras gana el mas
		// centrado en la mira, y la distancia solo decide entre los que no miras.
		const int32 Categoria = bLookedAt ? 1 : 0;
		const float Puntuacion = bLookedAt ? Dot : -DistanceSq;

		if (Categoria < BestCategoria)
		{
			continue;
		}
		if (Categoria == BestCategoria && Puntuacion <= BestPuntuacion)
		{
			continue;
		}

		BestCategoria = Categoria;
		BestPuntuacion = Puntuacion;
		Best = Actor;
	}

	return Best;
}

bool UInteractorComponent::TryInteract()
{
	AActor* Target = GetBestInteractable();
	if (Target == nullptr)
	{
		return false;
	}

	const bool bHandled = IInteractableInterface::Execute_Interact(Target, GetOwner());

	// El objetivo pudo destruirse durante Interact (un pickup consumido, por ejemplo).
	PruneAndBroadcast();

	return bHandled;
}

void UInteractorComponent::PruneAndBroadcast()
{
	Candidates.RemoveAll([](const TWeakObjectPtr<AActor>& Candidate)
	{
		return !Candidate.IsValid();
	});

	AActor* Best = GetBestInteractable();

	if (Best == LastBroadcastTarget.Get())
	{
		return;
	}

	LastBroadcastTarget = Best;

	const FText Prompt = (Best != nullptr)
		? IInteractableInterface::Execute_GetInteractionPrompt(Best)
		: FText::GetEmpty();

	OnInteractableChanged.Broadcast(Best, Prompt);
}
