// Space Mount - Core

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "SpaceMountSaveGame.generated.h"

/**
 * Una casilla guardada.
 *
 * Guarda ItemID y no un puntero al Data Asset por la regla 4 del proyecto: un
 * guardado tiene que sobrevivir a que el asset se mueva de carpeta o se
 * renombre el paquete. Al cargar, UItemRegistry traduce de vuelta.
 *
 * El indice va explicito porque el reparto por casillas es informacion real:
 * 128 de Helio-3 son 40/40/40/8 en cuatro casillas concretas, y el jugador las
 * ha colocado donde queria. Reconstruir con AddItem las recolocaria.
 */
USTRUCT(BlueprintType)
struct SPACEMOUNT_API FSavedSlot
{
	GENERATED_BODY()

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Guardado")
	int32 Index = 0;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Guardado")
	FName ItemID;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Guardado")
	int32 Quantity = 0;
};

/**
 * El contenido de un cofre.
 *
 * Se identifica por el nombre del actor en el nivel (ActorName), que es estable
 * mientras nadie lo renombre en el editor. No vale la posicion: un cofre puede
 * moverse al ajustar el mapa y el guardado seguiria siendo el suyo.
 */
USTRUCT(BlueprintType)
struct SPACEMOUNT_API FSavedContainer
{
	GENERATED_BODY()

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Guardado")
	FName ActorName;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Guardado")
	TArray<FSavedSlot> Slots;
};

/**
 * Un monton en el suelo.
 *
 * Se guardan TODOS los del mundo y al cargar se destruyen los que haya y se
 * recrean estos. Es mas simple y mas correcto que llevar una lista de "cual he
 * recogido ya": lo que hay en el suelo es justo lo que se vuelve a poner, sin
 * que importe si venia del mapa o lo tiro el jugador.
 */
USTRUCT(BlueprintType)
struct SPACEMOUNT_API FSavedPickup
{
	GENERATED_BODY()

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Guardado")
	FName ItemID;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Guardado")
	int32 Quantity = 1;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Guardado")
	FTransform Transform;

	/** El Blueprint del que nacio. Sin esto habria que adivinar con cual recrearlo. */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Guardado")
	FSoftClassPath Clase;
};

/**
 * La partida guardada.
 *
 * Todo lo que el jugador perderia al cerrar: donde esta, cuanta vida le queda,
 * que lleva encima, que hay en los cofres, que hay por el suelo y que recetas
 * ha desbloqueado. Nada de esto se deducia al reiniciar: UnlockRecipe vivia en
 * memoria y la mochila empezaba vacia.
 */
UCLASS(BlueprintType)
class SPACEMOUNT_API USpaceMountSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	/** Version del formato. Si algun dia cambia la forma, esto decide que hacer. */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Guardado")
	int32 Version = 1;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Guardado")
	FDateTime GuardadoEn;

	/** Nombre corto del mapa, para poder volver a el si la partida estaba en otro. */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Guardado")
	FName Mapa;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Guardado|Jugador")
	FVector Posicion = FVector::ZeroVector;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Guardado|Jugador")
	FRotator Rotacion = FRotator::ZeroRotator;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Guardado|Jugador")
	float Vida = 100.0f;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Guardado|Jugador")
	TArray<FSavedSlot> Mochila;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Guardado|Jugador")
	int32 RanuraEmpunada = 0;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Guardado|Mundo")
	TArray<FSavedContainer> Cofres;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Guardado|Mundo")
	TArray<FSavedPickup> Suelo;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Guardado|Crafteo")
	TArray<FName> RecetasDesbloqueadas;

	/** Una linea para la UI: "L_TestSandbox - 01/01/2027 14:32". */
	UFUNCTION(BlueprintPure, Category = "Guardado")
	FText GetResumen() const;
};
