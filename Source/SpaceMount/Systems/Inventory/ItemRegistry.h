// Space Mount - Systems/Inventory

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "ItemRegistry.generated.h"

class UItemDataAsset;

/**
 * Traduce un ItemID a su Data Asset.
 *
 * Hace falta porque la regla del proyecto dice que las recetas referencian
 * `FName ItemID` y nunca rutas de asset ni punteros: una receta sabe que gasta
 * "Chatarra" y produce "KitParches", pero para meter el resultado en la mochila
 * alguien tiene que dar con el UItemDataAsset que hay detras de ese nombre.
 *
 * El catalogo se construye la PRIMERA VEZ que se pregunta, no al arrancar, y se
 * queda cacheado en el subsistema de la GameInstance: sobrevive a los cambios de
 * nivel, que es justo lo que se quiere de un catalogo.
 */
UCLASS()
class SPACEMOUNT_API UItemRegistry : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	/** El item con ese ItemID, o nullptr si no existe ninguno. */
	UFUNCTION(BlueprintPure, Category = "Space Mount|Items")
	UItemDataAsset* FindItem(FName ItemID);

	/** Cuantos items conoce. Util para comprobar que el catalogo se construyo. */
	UFUNCTION(BlueprintPure, Category = "Space Mount|Items")
	int32 GetNumItems();

	/** Vuelve a leer el catalogo. Para el editor, cuando se anade un item nuevo. */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Items")
	void Reconstruir();

	/** Atajo desde cualquier actor, para no tener que encadenar GetGameInstance. */
	static UItemRegistry* De(const UObject* Contexto);

private:
	void ConstruirSiHaceFalta();

	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<UItemDataAsset>> PorID;

	bool bConstruido = false;
};
