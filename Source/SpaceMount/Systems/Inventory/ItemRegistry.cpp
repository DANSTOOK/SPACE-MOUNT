// Space Mount - Systems/Inventory

#include "Systems/Inventory/ItemRegistry.h"
#include "Systems/Inventory/ItemDataAsset.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Engine/GameInstance.h"

UItemRegistry* UItemRegistry::De(const UObject* Contexto)
{
	if (Contexto == nullptr)
	{
		return nullptr;
	}

	const UWorld* const Mundo = Contexto->GetWorld();
	UGameInstance* const Partida = (Mundo != nullptr) ? Mundo->GetGameInstance() : nullptr;
	return (Partida != nullptr) ? Partida->GetSubsystem<UItemRegistry>() : nullptr;
}

void UItemRegistry::ConstruirSiHaceFalta()
{
	if (bConstruido)
	{
		return;
	}

	Reconstruir();
}

void UItemRegistry::Reconstruir()
{
	PorID.Reset();

	// Se pregunta al AssetRegistry y no al AssetManager a proposito: el
	// AssetManager necesita PrimaryAssetTypesToScan en DefaultGame.ini y, si
	// falta esa linea, devuelve una lista vacia sin decir nada. Un catalogo que
	// se queda mudo y vacio es justo el fallo que no se ve hasta que una receta
	// no produce nada.
	IAssetRegistry& Registro = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();

	FARFilter Filtro;
	Filtro.ClassPaths.Add(UItemDataAsset::StaticClass()->GetClassPathName());
	Filtro.bRecursiveClasses = true;

	TArray<FAssetData> Encontrados;
	Registro.GetAssets(Filtro, Encontrados);

	for (const FAssetData& Dato : Encontrados)
	{
		// Carga sincrona: son veintitres assets de datos, sin mallas ni texturas
		// dentro —esas son soft refs—, y quien pregunta por un item lo necesita
		// en ese mismo fotograma para meterlo en la mochila.
		UItemDataAsset* const Item = Cast<UItemDataAsset>(Dato.GetAsset());
		if (Item == nullptr || Item->ItemID.IsNone())
		{
			continue;
		}

		if (const TObjectPtr<UItemDataAsset>* const Repetido = PorID.Find(Item->ItemID))
		{
			UE_LOG(LogTemp, Warning,
				TEXT("ItemRegistry: dos items con el mismo ItemID '%s' (%s y %s). Se queda el primero."),
				*Item->ItemID.ToString(), *(*Repetido)->GetName(), *Item->GetName());
			continue;
		}

		PorID.Add(Item->ItemID, Item);
	}

	bConstruido = true;

	UE_LOG(LogTemp, Log, TEXT("ItemRegistry: %d items en el catalogo."), PorID.Num());
}

UItemDataAsset* UItemRegistry::FindItem(FName ItemID)
{
	if (ItemID.IsNone())
	{
		return nullptr;
	}

	ConstruirSiHaceFalta();

	TObjectPtr<UItemDataAsset>* const Encontrado = PorID.Find(ItemID);
	return (Encontrado != nullptr) ? Encontrado->Get() : nullptr;
}

int32 UItemRegistry::GetNumItems()
{
	ConstruirSiHaceFalta();
	return PorID.Num();
}
