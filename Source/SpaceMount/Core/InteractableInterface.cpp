// Space Mount - Core

#include "Core/InteractableInterface.h"

#define LOCTEXT_NAMESPACE "SpaceMountInteraction"

bool IInteractableInterface::Interact_Implementation(AActor* Interactor)
{
	return false;
}

bool IInteractableInterface::CanInteract_Implementation(AActor* Interactor) const
{
	return Interactor != nullptr;
}

bool IInteractableInterface::OpensPanel_Implementation() const
{
	// Por defecto no: la mayoria de interactuables (los pickups) se resuelven al vuelo.
	return false;
}

FText IInteractableInterface::GetInteractionPrompt_Implementation() const
{
	return LOCTEXT("DefaultPrompt", "Interactuar");
}

#undef LOCTEXT_NAMESPACE
