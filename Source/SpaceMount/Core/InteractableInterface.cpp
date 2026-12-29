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

FText IInteractableInterface::GetInteractionPrompt_Implementation() const
{
	return LOCTEXT("DefaultPrompt", "Interactuar");
}

#undef LOCTEXT_NAMESPACE
