// Space Mount - Core

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "CombatPoseInterface.generated.h"

/**
 * «Llevo el arma lista». Lo pregunta el Animation Blueprint.
 *
 * Existe por un fallo concreto y documentado: ABP_Astronaut lo sirve tanto el
 * jugador como el enemigo, y la rama del enemigo era un cast a AEnemyBase que
 * NO prende desde el DSL de Blueprint. El enemigo nunca sostenia la guardia.
 *
 * Una interfaz lo arregla sin casts, que ademas es la regla 2 del proyecto: el
 * AnimBP pregunta «tu, el que seas, ¿llevas el arma lista?» y quien no
 * implemente la interfaz devuelve falso por defecto, sin romperse. Un dron o
 * una torreta entran igual sin tocar el AnimBP.
 */
UINTERFACE(MinimalAPI, Blueprintable, meta = (DisplayName = "Combat Pose Interface"))
class UCombatPoseInterface : public UInterface
{
	GENERATED_BODY()
};

class SPACEMOUNT_API ICombatPoseInterface
{
	GENERATED_BODY()

public:
	/** Cierto = pose de guardia, arma por delante. Falso por defecto. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Space Mount|Combate")
	bool IsWeaponReady() const;
	virtual bool IsWeaponReady_Implementation() const { return false; }
};
