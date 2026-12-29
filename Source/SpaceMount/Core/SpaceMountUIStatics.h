// Space Mount - Core: ajustes de Slate que no se pueden tocar desde Blueprint.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "SpaceMountUIStatics.generated.h"

/**
 * Lo que Slate solo deja cambiar desde C++.
 *
 * El umbral de arrastre no es una variable de consola ni una opcion del
 * proyecto: vive en FSlateApplication y por defecto se fuerza a 5 px como
 * minimo en escritorio (SetupPhysicalSensitivities). Con ese umbral hay que
 * mover el raton un buen trecho antes de que la casilla empiece a arrastrarse,
 * y el inventario se siente pastoso.
 */
UCLASS()
class SPACEMOUNT_API USpaceMountUIStatics : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Pixeles que hay que mover con el boton pulsado antes de que Slate
	 * considere que estas arrastrando.
	 *
	 * Cuidado con poner 0: entonces un clic quieto tambien cuenta como
	 * arrastre, y eso se come el clic que marca la casilla. Uno o dos pixeles
	 * dan arrastre inmediato sin perder el clic.
	 */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|UI", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "20.0"))
	static void SetDragTriggerDistance(float Pixels);

	UFUNCTION(BlueprintPure, Category = "Space Mount|UI")
	static float GetDragTriggerDistance();

	/**
	 * Devuelve el umbral al valor que tenia antes de la primera llamada a
	 * SetDragTriggerDistance. Importa en el editor: Slate es de toda la
	 * aplicacion, asi que sin esto el editor se queda con el umbral del juego
	 * despues de parar la partida.
	 */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|UI")
	static void RestoreDragTriggerDistance();
};
