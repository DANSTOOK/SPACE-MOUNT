// Space Mount - Systems/Crafting

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Systems/Crafting/CraftingTypes.h"
#include "CraftingComponent.generated.h"

class UInventoryComponent;
class UItemDataAsset;
class UDataTable;

/** Se ha fabricado algo. Lo escuchan el HUD (toast) y el audio. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnItemCrafted, UItemDataAsset*, Item, int32, Amount);

/** No se pudo: la UI dice por que en vez de no hacer nada. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnCraftFailed, FName, RecipeID, const FText&, Motivo);

/** Se ha aprendido una receta nueva: la lista se repinta. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnRecipeUnlocked, FName, RecipeID);

/**
 * Fabrica objetos gastando lo que hay en el UInventoryComponent del mismo actor.
 *
 * Dirigido por eventos, sin Tick: se craftea cuando el jugador pulsa, y la UI se
 * entera por delegados. El componente no conoce UMG ni la UI conoce la tabla de
 * recetas: GetRecipeViews() devuelve todo masticado.
 */
UCLASS(ClassGroup = (SpaceMount), meta = (BlueprintSpawnableComponent, DisplayName = "Crafting Component"))
class SPACEMOUNT_API UCraftingComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCraftingComponent();

	UPROPERTY(BlueprintAssignable, Category = "Space Mount|Crafting|Events")
	FOnItemCrafted OnItemCrafted;

	UPROPERTY(BlueprintAssignable, Category = "Space Mount|Crafting|Events")
	FOnCraftFailed OnCraftFailed;

	UPROPERTY(BlueprintAssignable, Category = "Space Mount|Crafting|Events")
	FOnRecipeUnlocked OnRecipeUnlocked;

	/**
	 * Fabrica Times veces la receta.
	 *
	 * Comprueba TODO antes de tocar nada —materiales, estacion y que el
	 * resultado quepa—, asi que un crafteo que falla no se come los materiales.
	 * Es la misma regla que los cofres: preguntar antes de quitar.
	 *
	 * @param StationID  La estacion en la que estas, o vacio si estas a pelo.
	 * @return true si se fabrico.
	 */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Crafting")
	bool Craft(FName RecipeID, int32 Times = 1, FName StationID = NAME_None);

	UFUNCTION(BlueprintPure, Category = "Space Mount|Crafting")
	bool CanCraft(FName RecipeID, int32 Times = 1, FName StationID = NAME_None) const;

	/** Cuantas veces seguidas cabe hacerla. 0 = ninguna. */
	UFUNCTION(BlueprintPure, Category = "Space Mount|Crafting")
	int32 GetMaxCraftable(FName RecipeID, FName StationID = NAME_None) const;

	/**
	 * Las recetas que el jugador puede ver aqui, ya resueltas para la UI:
	 * las de mano siempre, y las de StationID si esta en una estacion.
	 *
	 * @param bOnlyCraftable  Solo las que se pueden hacer ya. Por defecto salen
	 *                        todas, con sus ingredientes en rojo: ver lo que no
	 *                        puedes hacer todavia es la mitad de la gracia.
	 */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Crafting")
	TArray<FCraftingRecipeView> GetRecipeViews(FName StationID = NAME_None, bool bOnlyCraftable = false) const;

	/** Una sola receta resuelta, para el panel de detalle. */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Crafting")
	bool GetRecipeView(FName RecipeID, FCraftingRecipeView& OutView, FName StationID = NAME_None) const;

	UFUNCTION(BlueprintPure, Category = "Space Mount|Crafting")
	bool IsRecipeUnlocked(FName RecipeID) const { return UnlockedRecipes.Contains(RecipeID); }

	/** Aprender una receta: lo llamara una mision o un datapad. */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Crafting")
	bool UnlockRecipe(FName RecipeID);

	/** Los desbloqueos que no vienen de bUnlockedByDefault, para guardarlos. */
	UFUNCTION(BlueprintPure, Category = "Space Mount|Crafting")
	TArray<FName> GetUnlockedRecipes() const { return UnlockedRecipes.Array(); }

	/** Repone los desbloqueos al cargar una partida. */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Crafting")
	void RestoreUnlockedRecipes(const TArray<FName>& Recetas);

	UFUNCTION(BlueprintPure, Category = "Space Mount|Crafting")
	UInventoryComponent* GetInventory() const;

protected:
	virtual void BeginPlay() override;

	/**
	 * La tabla de recetas, con filas FCraftingRecipe. Se pone en el Blueprint
	 * del personaje; asi un NPC fabricante puede llevar otra distinta.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Space Mount|Crafting")
	TObjectPtr<UDataTable> RecipeTable;

private:
	/** La fila, o nullptr. No avisa al log: lo hace quien la pide. */
	const FCraftingRecipe* BuscarReceta(FName RecipeID) const;

	/**
	 * Lo que impide hacer la receta ahora mismo, o texto vacio si nada lo
	 * impide. Una sola funcion para que CanCraft, Craft y la UI no puedan
	 * contestar cosas distintas.
	 */
	FText Impedimento(const FCraftingRecipe& Receta, int32 Times, FName StationID) const;

	/** Recetas que el jugador conoce. Se siembra en BeginPlay con bUnlockedByDefault. */
	UPROPERTY(Transient)
	TSet<FName> UnlockedRecipes;
};
