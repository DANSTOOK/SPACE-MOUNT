// Space Mount - Systems/Crafting

#include "Systems/Crafting/CraftingComponent.h"
#include "Systems/Inventory/InventoryComponent.h"
#include "Systems/Inventory/ItemDataAsset.h"
#include "Systems/Inventory/ItemRegistry.h"
#include "Engine/DataTable.h"

#define LOCTEXT_NAMESPACE "SpaceMountCrafting"

UCraftingComponent::UCraftingComponent()
{
	// Regla del proyecto: el crafteo va por eventos, nunca por fotograma.
	PrimaryComponentTick.bCanEverTick = false;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UCraftingComponent::BeginPlay()
{
	Super::BeginPlay();

	if (RecipeTable == nullptr)
	{
		return;
	}

	// Las recetas de serie se siembran aqui y no se consultan cada vez: asi
	// desbloquear una mas tarde es anadir al conjunto, y la regla es la misma
	// para las dos.
	RecipeTable->ForeachRow<FCraftingRecipe>(TEXT("UCraftingComponent::BeginPlay"),
		[this](const FName& Nombre, const FCraftingRecipe& Receta)
		{
			if (Receta.bUnlockedByDefault)
			{
				UnlockedRecipes.Add(Nombre);
			}
		});
}

UInventoryComponent* UCraftingComponent::GetInventory() const
{
	const AActor* const Duenyo = GetOwner();
	return (Duenyo != nullptr) ? Duenyo->FindComponentByClass<UInventoryComponent>() : nullptr;
}

const FCraftingRecipe* UCraftingComponent::BuscarReceta(FName RecipeID) const
{
	if (RecipeTable == nullptr || RecipeID.IsNone())
	{
		return nullptr;
	}

	return RecipeTable->FindRow<FCraftingRecipe>(RecipeID, TEXT("UCraftingComponent"), /*bWarnIfRowMissing=*/false);
}

FText UCraftingComponent::Impedimento(const FCraftingRecipe& Receta, int32 Times, FName StationID) const
{
	if (Times <= 0)
	{
		return LOCTEXT("CraftVecesCero", "Cantidad invalida.");
	}

	// La estacion primero: es lo que el jugador puede arreglar andando, y
	// decirselo antes que "te falta chatarra" evita que se ponga a minar para
	// nada.
	if (!Receta.RequiredStation.IsNone() && Receta.RequiredStation != StationID)
	{
		return FText::Format(LOCTEXT("CraftSinEstacion", "Necesitas {0}."),
			FText::FromName(Receta.RequiredStation));
	}

	const UInventoryComponent* const Inventario = GetInventory();
	if (Inventario == nullptr)
	{
		return LOCTEXT("CraftSinInventario", "Sin inventario.");
	}

	for (const FCraftingIngredient& Ingrediente : Receta.Inputs)
	{
		const int32 Hacen = Ingrediente.Quantity * Times;
		if (!Inventario->HasItem(Ingrediente.ItemID, Hacen))
		{
			return FText::Format(LOCTEXT("CraftFaltaMaterial", "Faltan materiales: {0} x{1}."),
				FText::FromName(Ingrediente.ItemID), FText::AsNumber(Hacen));
		}
	}

	UItemRegistry* const Catalogo = UItemRegistry::De(this);
	UItemDataAsset* const Resultado = (Catalogo != nullptr) ? Catalogo->FindItem(Receta.OutputItemID) : nullptr;
	if (Resultado == nullptr)
	{
		return FText::Format(LOCTEXT("CraftSinResultado", "El item '{0}' no existe en el catalogo."),
			FText::FromName(Receta.OutputItemID));
	}

	// Se mira si CABE antes de gastar nada. Sin esto, craftear con la mochila
	// llena se comeria los materiales y tiraria el resultado, que es la peor
	// forma posible de fallar.
	//
	// Ojo: GetAcceptableAmount mira el inventario TAL COMO ESTA, sin contar el
	// hueco que dejaran los materiales al gastarse, asi que es conservador.
	// Preferible a prometer un hueco que luego no aparece.
	const int32 Produce = Receta.OutputQuantity * Times;
	if (Inventario->GetAcceptableAmount(Resultado) < Produce)
	{
		return LOCTEXT("CraftSinSitio", "No cabe en la mochila.");
	}

	return FText::GetEmpty();
}

bool UCraftingComponent::CanCraft(FName RecipeID, int32 Times, FName StationID) const
{
	const FCraftingRecipe* const Receta = BuscarReceta(RecipeID);
	if (Receta == nullptr || !IsRecipeUnlocked(RecipeID))
	{
		return false;
	}

	return Impedimento(*Receta, Times, StationID).IsEmpty();
}

int32 UCraftingComponent::GetMaxCraftable(FName RecipeID, FName StationID) const
{
	const FCraftingRecipe* const Receta = BuscarReceta(RecipeID);
	if (Receta == nullptr || !IsRecipeUnlocked(RecipeID))
	{
		return 0;
	}

	if (!Receta->RequiredStation.IsNone() && Receta->RequiredStation != StationID)
	{
		return 0;
	}

	const UInventoryComponent* const Inventario = GetInventory();
	if (Inventario == nullptr)
	{
		return 0;
	}

	// Manda el ingrediente mas escaso. Sin ingredientes el limite seria
	// infinito, asi que una receta que no gasta nada se queda en una.
	int32 Tope = Receta->Inputs.Num() > 0 ? MAX_int32 : 1;
	for (const FCraftingIngredient& Ingrediente : Receta->Inputs)
	{
		if (Ingrediente.Quantity <= 0)
		{
			continue;
		}

		Tope = FMath::Min(Tope, Inventario->GetItemCount(Ingrediente.ItemID) / Ingrediente.Quantity);
	}

	return FMath::Max(Tope, 0);
}

bool UCraftingComponent::Craft(FName RecipeID, int32 Times, FName StationID)
{
	const FCraftingRecipe* const Receta = BuscarReceta(RecipeID);
	if (Receta == nullptr)
	{
		OnCraftFailed.Broadcast(RecipeID, LOCTEXT("CraftSinReceta", "Esa receta no existe."));
		return false;
	}

	if (!IsRecipeUnlocked(RecipeID))
	{
		OnCraftFailed.Broadcast(RecipeID, LOCTEXT("CraftBloqueada", "Todavia no conoces esa receta."));
		return false;
	}

	const FText Problema = Impedimento(*Receta, Times, StationID);
	if (!Problema.IsEmpty())
	{
		OnCraftFailed.Broadcast(RecipeID, Problema);
		return false;
	}

	UInventoryComponent* const Inventario = GetInventory();
	UItemRegistry* const Catalogo = UItemRegistry::De(this);
	UItemDataAsset* const Resultado = Catalogo->FindItem(Receta->OutputItemID);

	// A partir de aqui ya no puede fallar: Impedimento ha comprobado materiales,
	// estacion y sitio, y nadie mas toca el inventario en medio porque esto no
	// es asincrono.
	for (const FCraftingIngredient& Ingrediente : Receta->Inputs)
	{
		Inventario->RemoveItemByID(Ingrediente.ItemID, Ingrediente.Quantity * Times);
	}

	const int32 Produce = Receta->OutputQuantity * Times;
	const int32 Metidos = Inventario->AddItem(Resultado, Produce);

	if (Metidos < Produce)
	{
		// No deberia pasar nunca —Impedimento mira GetAcceptableAmount—, pero si
		// pasa es mejor saberlo que perder objetos en silencio.
		UE_LOG(LogTemp, Warning,
			TEXT("Crafteo '%s': se produjeron %d y solo entraron %d. Se pierden %d."),
			*RecipeID.ToString(), Produce, Metidos, Produce - Metidos);
	}

	OnItemCrafted.Broadcast(Resultado, Metidos);
	return true;
}

bool UCraftingComponent::UnlockRecipe(FName RecipeID)
{
	if (BuscarReceta(RecipeID) == nullptr || UnlockedRecipes.Contains(RecipeID))
	{
		return false;
	}

	UnlockedRecipes.Add(RecipeID);
	OnRecipeUnlocked.Broadcast(RecipeID);
	return true;
}

bool UCraftingComponent::GetRecipeView(FName RecipeID, FCraftingRecipeView& OutView, FName StationID) const
{
	const FCraftingRecipe* const Receta = BuscarReceta(RecipeID);
	if (Receta == nullptr)
	{
		return false;
	}

	UItemRegistry* const Catalogo = UItemRegistry::De(this);
	const UInventoryComponent* const Inventario = GetInventory();

	OutView = FCraftingRecipeView();
	OutView.RecipeID = RecipeID;
	OutView.DisplayName = Receta->DisplayName;
	OutView.Description = Receta->Description;
	OutView.OutputQuantity = Receta->OutputQuantity;
	OutView.OutputItem = (Catalogo != nullptr) ? Catalogo->FindItem(Receta->OutputItemID) : nullptr;

	for (const FCraftingIngredient& Ingrediente : Receta->Inputs)
	{
		FCraftingIngredientView Vista;
		Vista.ItemID = Ingrediente.ItemID;
		Vista.Needed = Ingrediente.Quantity;
		Vista.Item = (Catalogo != nullptr) ? Catalogo->FindItem(Ingrediente.ItemID) : nullptr;
		Vista.Owned = (Inventario != nullptr) ? Inventario->GetItemCount(Ingrediente.ItemID) : 0;
		Vista.bEnough = Vista.Owned >= Vista.Needed;
		OutView.Ingredients.Add(Vista);
	}

	OutView.Blocker = Impedimento(*Receta, 1, StationID);
	OutView.bCanCraft = IsRecipeUnlocked(RecipeID) && OutView.Blocker.IsEmpty();
	OutView.MaxCraftable = GetMaxCraftable(RecipeID, StationID);

	return true;
}

TArray<FCraftingRecipeView> UCraftingComponent::GetRecipeViews(FName StationID, bool bOnlyCraftable) const
{
	TArray<FCraftingRecipeView> Vistas;
	if (RecipeTable == nullptr)
	{
		return Vistas;
	}

	TArray<FName> Nombres = RecipeTable->GetRowNames();
	for (const FName& Nombre : Nombres)
	{
		const FCraftingRecipe* const Receta = RecipeTable->FindRow<FCraftingRecipe>(Nombre, TEXT("GetRecipeViews"), false);
		if (Receta == nullptr || !IsRecipeUnlocked(Nombre))
		{
			continue;
		}

		// En una estacion se ven TAMBIEN las de mano: estar en el banco no te
		// quita poder hacer un kit de parches.
		if (!Receta->RequiredStation.IsNone() && Receta->RequiredStation != StationID)
		{
			continue;
		}

		FCraftingRecipeView Vista;
		if (!GetRecipeView(Nombre, Vista, StationID))
		{
			continue;
		}

		if (bOnlyCraftable && !Vista.bCanCraft)
		{
			continue;
		}

		Vistas.Add(MoveTemp(Vista));
	}

	return Vistas;
}

#undef LOCTEXT_NAMESPACE

void UCraftingComponent::RestoreUnlockedRecipes(const TArray<FName>& Recetas)
{
	// No se limpia el conjunto: BeginPlay ya metio las de bUnlockedByDefault y
	// esas son del catalogo, no de la partida. El guardado solo suma.
	for (const FName& Receta : Recetas)
	{
		if (BuscarReceta(Receta) != nullptr)
		{
			UnlockedRecipes.Add(Receta);
		}
	}
}
