// Space Mount - Systems/Crafting

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "CraftingTypes.generated.h"

class UItemDataAsset;

/**
 * Un ingrediente de una receta: que item y cuanto.
 *
 * Se referencia por ItemID y no por puntero al asset, que es la regla 4 del
 * proyecto: una receta tiene que poder escribirse en una Data Table sin saber
 * donde vive el Data Asset, y sobrevivir a que alguien mueva la carpeta.
 */
USTRUCT(BlueprintType)
struct SPACEMOUNT_API FCraftingIngredient
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Receta")
	FName ItemID;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Receta", meta = (ClampMin = "1", UIMin = "1"))
	int32 Quantity = 1;
};

/**
 * Una fila de DT_CraftingRecipes. El NOMBRE DE LA FILA es el identificador de la
 * receta: no se repite dentro del struct para que no puedan divergir.
 */
USTRUCT(BlueprintType)
struct SPACEMOUNT_API FCraftingRecipe : public FTableRowBase
{
	GENERATED_BODY()

	/** Lo que lee el jugador en la lista. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Receta")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Receta", meta = (MultiLine = "true"))
	FText Description;

	/** Lo que se gasta. Vacio significa que sale de la nada, que casi siempre es un error de datos. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Receta")
	TArray<FCraftingIngredient> Inputs;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Receta")
	FName OutputItemID;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Receta", meta = (ClampMin = "1", UIMin = "1"))
	int32 OutputQuantity = 1;

	/**
	 * Estacion que hace falta. Vacio = se craftea a mano, en cualquier sitio.
	 *
	 * Es un FName y no una clase de actor para que una receta no dependa de un
	 * Blueprint concreto: dos bancos de trabajo distintos pueden declarar el
	 * mismo StationID y las dos valen.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Receta")
	FName RequiredStation;

	/** Si el jugador la conoce desde el principio. Falso = hay que desbloquearla. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Receta")
	bool bUnlockedByDefault = true;
};

/** Un ingrediente ya resuelto para la UI: el asset, lo que pide y lo que llevas. */
USTRUCT(BlueprintType)
struct SPACEMOUNT_API FCraftingIngredientView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Receta")
	FName ItemID;

	UPROPERTY(BlueprintReadOnly, Category = "Receta")
	TObjectPtr<UItemDataAsset> Item = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Receta")
	int32 Needed = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Receta")
	int32 Owned = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Receta")
	bool bEnough = false;
};

/**
 * Una receta ya masticada para la UI: los assets resueltos, cuanto llevas de
 * cada cosa y si puedes hacerla.
 *
 * Existe para que el widget no tenga que conocer el catalogo ni contar nada,
 * igual que la rejilla del inventario solo recorre GetSlots(). Todo el calculo
 * se hace una vez, en C++, y la UI solo pinta.
 */
USTRUCT(BlueprintType)
struct SPACEMOUNT_API FCraftingRecipeView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Receta")
	FName RecipeID;

	UPROPERTY(BlueprintReadOnly, Category = "Receta")
	FText DisplayName;

	UPROPERTY(BlueprintReadOnly, Category = "Receta")
	FText Description;

	UPROPERTY(BlueprintReadOnly, Category = "Receta")
	TObjectPtr<UItemDataAsset> OutputItem = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Receta")
	int32 OutputQuantity = 1;

	UPROPERTY(BlueprintReadOnly, Category = "Receta")
	TArray<FCraftingIngredientView> Ingredients;

	/** Si se puede hacer AHORA: materiales, estacion y sitio en la mochila. */
	UPROPERTY(BlueprintReadOnly, Category = "Receta")
	bool bCanCraft = false;

	/** Cuantas veces seguidas cabe hacerla con lo que llevas. */
	UPROPERTY(BlueprintReadOnly, Category = "Receta")
	int32 MaxCraftable = 0;

	/** Por que no se puede, para que la UI lo diga en vez de dejar el boton muerto. */
	UPROPERTY(BlueprintReadOnly, Category = "Receta")
	FText Blocker;
};
