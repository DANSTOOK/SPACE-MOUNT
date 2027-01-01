// Space Mount - Core

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "SaveGameSubsystem.generated.h"

class USpaceMountSaveGame;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPartidaGuardada, FString, Ranura);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPartidaCargada, FString, Ranura);

/**
 * Guardar y cargar la partida.
 *
 * Va en un UGameInstanceSubsystem y no en el GameMode ni en el controlador
 * porque cargar puede cambiar de mapa: el GameMode muere con el nivel y se
 * llevaria por delante la partida a medio aplicar. La GameInstance sobrevive
 * al cambio, que es justo lo que hace falta para aplicar los datos DESPUES de
 * que el mapa nuevo haya arrancado.
 *
 * El guardado no congela el mundo entero: guarda lo que el jugador perderia y
 * notaria. Enemigos, luces y cofres sin tocar se regeneran solos del mapa.
 */
UCLASS()
class SPACEMOUNT_API USaveGameSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/**
	 * El subsistema, desde cualquier sitio con contexto de mundo.
	 *
	 * Hace falta porque el nodo GetGameInstanceSubsystem es interno del editor
	 * y el DSL de Blueprints no lo puede colocar: la llamada de verdad esta
	 * marcada BlueprintInternalUseOnly. Un estatico propio lo resuelve y de
	 * paso evita cachear el subsistema en el peon, que no sobreviviria a un
	 * cambio de mapa.
	 */
	UFUNCTION(BlueprintPure, Category = "Space Mount|Guardado", meta = (WorldContext = "Contexto"))
	static USaveGameSubsystem* Obtener(const UObject* Contexto);

	/** Ranura por defecto, la que usan la tecla rapida y el menu. */
	UFUNCTION(BlueprintPure, Category = "Space Mount|Guardado")
	static FString RanuraPorDefecto() { return TEXT("SpaceMount_01"); }

	UFUNCTION(BlueprintCallable, Category = "Space Mount|Guardado")
	bool GuardarPartida(const FString& Ranura);

	/**
	 * Carga una partida. Si estaba en otro mapa, abre ese mapa y aplica los
	 * datos cuando haya arrancado; por eso devuelve true sin haber aplicado
	 * nada todavia y quien quiera enterarse escucha OnPartidaCargada.
	 */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Guardado")
	bool CargarPartida(const FString& Ranura);

	UFUNCTION(BlueprintPure, Category = "Space Mount|Guardado")
	bool HayPartida(const FString& Ranura) const;

	UFUNCTION(BlueprintCallable, Category = "Space Mount|Guardado")
	bool BorrarPartida(const FString& Ranura);

	/** Lee la partida sin aplicarla, para pintar "mapa y fecha" en el menu. */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Guardado")
	USpaceMountSaveGame* LeerPartida(const FString& Ranura) const;

	UPROPERTY(BlueprintAssignable, Category = "Space Mount|Guardado|Eventos")
	FOnPartidaGuardada OnPartidaGuardada;

	UPROPERTY(BlueprintAssignable, Category = "Space Mount|Guardado|Eventos")
	FOnPartidaCargada OnPartidaCargada;

private:
	void AplicarAlMundo(USpaceMountSaveGame* Datos, UWorld* Mundo);
	void AlCargarMapa(UWorld* Mundo);
	void AplicarPendiente();

	/** Nombre del mapa sin el prefijo UEDPIE_0_ que le pone el editor. */
	static FName NombreDeMapa(const UWorld* Mundo);

	/** La partida que espera a que el mapa nuevo termine de arrancar. */
	UPROPERTY(Transient)
	TObjectPtr<USpaceMountSaveGame> Pendiente;

	FString RanuraPendiente;
	FDelegateHandle HandleMapaCargado;
	FTimerHandle HandleAplicar;
};
