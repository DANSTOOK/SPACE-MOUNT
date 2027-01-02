// Space Mount - Systems/Combat

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DamageNumberWidget.generated.h"

class UTextBlock;

/**
 * El numero de dano, en UMG.
 *
 * Antes era un UTextRenderComponent en el mundo, y por eso se veia borroso:
 * el texto de mundo se rasteriza a un tamano y luego la perspectiva lo
 * escala, asi que a cualquier distancia que no sea la suya sale blando. Lo
 * que hacen los shooters es dibujarlo en espacio de PANTALLA, proyectando el
 * punto de impacto: el texto se rasteriza al tamano al que se ve y queda
 * nitido siempre.
 *
 * La clase solo expone el gancho; quien pinta es el Blueprint, como el resto
 * de la UI de este proyecto.
 */
UCLASS(Abstract)
class SPACEMOUNT_API UDamageNumberWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/**
	 * Escribe la cifra y su color.
	 *
	 * La escala va aparte del color porque un critico se lee antes por el
	 * tamano que por el tono, sobre todo sobre el terreno lunar claro.
	 */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Dano")
	void Pintar(int32 Cantidad, FLinearColor Color, float Escala);

protected:
	/**
	 * El TextBlock del widget, atado por nombre.
	 *
	 * BindWidget en vez de un evento de Blueprint: el grafo de un widget
	 * recien creado nace vacio y montarlo por DSL es terreno resbaladizo,
	 * mientras que esto es una sola linea y falla en COMPILACION si el
	 * Blueprint no tiene un widget llamado "Cifra". Mejor un error que un
	 * numero que no se pinta.
	 */
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget), Category = "Space Mount|Dano")
	TObjectPtr<UTextBlock> Cifra;
};
