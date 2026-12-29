// Space Mount - Core

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "InteractableInterface.generated.h"

/**
 * Contrato de interaccion para cualquier actor con el que Matteo pueda interactuar
 * pulsando la tecla de uso: pickups, repetidores, terminales, estaciones de crafteo.
 *
 * Todos los metodos son BlueprintNativeEvent: tienen implementacion por defecto en C++
 * y pueden sobrescribirse en Blueprint sin tocar el modulo nativo.
 */
UINTERFACE(MinimalAPI, BlueprintType, meta = (DisplayName = "Interactable Interface"))
class UInteractableInterface : public UInterface
{
	GENERATED_BODY()
};

class SPACEMOUNT_API IInteractableInterface
{
	GENERATED_BODY()

public:
	/** Ejecuta la interaccion. Devuelve true si tuvo algun efecto. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Space Mount|Interaction")
	bool Interact(AActor* Interactor);
	virtual bool Interact_Implementation(AActor* Interactor);

	/** Filtro previo: permite rechazar la interaccion (inventario lleno, puerta bloqueada...). */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Space Mount|Interaction")
	bool CanInteract(AActor* Interactor) const;
	virtual bool CanInteract_Implementation(AActor* Interactor) const;

	/** Texto que la UI muestra al apuntar/acercarse. Ej: "Recoger Helio-3 x3". */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Space Mount|Interaction")
	FText GetInteractionPrompt() const;
	virtual FText GetInteractionPrompt_Implementation() const;
};
