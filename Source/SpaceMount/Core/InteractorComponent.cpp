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

	const FVector OwnerLocation = Owner->GetActorLocation();

	AActor* Best = nullptr;
	float BestDistanceSq = TNumericLimits<float>::Max();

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

		const float DistanceSq = FVector::DistSquared(OwnerLocation, Actor->GetActorLocation());
		if (DistanceSq < BestDistanceSq)
		{
			BestDistanceSq = DistanceSq;
			Best = Actor;
		}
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
