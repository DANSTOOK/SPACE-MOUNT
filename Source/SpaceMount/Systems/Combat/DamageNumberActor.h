// Space Mount - Systems/Combat

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DamageNumberActor.generated.h"

class UWidgetComponent;
class UDamageNumberWidget;

/**
 * El numero de dano que sube sobre el enemigo al acertarle.
 *
 * Es texto en el MUNDO (UTextRenderComponent), no un widget de UMG. Un widget
 * pediria un asset de interfaz y un grafo de Blueprint que pusiera el texto,
 * y desde C++ no se puede rellenar un TextBlock de un widget cualquiera sin
 * una clase base propia. El texto de mundo se crea, se colorea y se escribe
 * entero desde aqui, y ademas encoge solo con la distancia, que es lo que se
 * quiere: un tiro lejano no tiene por que gritar mas que uno cercano.
 *
 * Este actor SI tiene Tick, y es presentacion pura: vive menos de un segundo,
 * sube, se desvanece y se destruye. La regla del proyecto prohibe Tick para
 * inventario, dano y crafteo; el dano ya se aplico antes de que esto exista.
 */
UCLASS(Blueprintable, meta = (DisplayName = "Damage Number"))
class SPACEMOUNT_API ADamageNumberActor : public AActor
{
	GENERATED_BODY()

public:
	ADamageNumberActor();

	/**
	 * Genera un numero en el mundo. Devuelve nulo si no habia clase o mundo.
	 *
	 * MultiplicadorZona pinta el color: por encima del umbral critico sale en
	 * ambar, un disparo que mata en rojo, y lo normal en blanco. Es el mismo
	 * criterio que el marcador de impacto, para que los dos cuenten lo mismo.
	 */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Dano", meta = (WorldContext = "Contexto"))
	static ADamageNumberActor* Mostrar(const UObject* Contexto, TSubclassOf<ADamageNumberActor> Clase,
		FVector Lugar, float Cantidad, float MultiplicadorZona, bool bMortal);

	/** Escribe la cifra y decide el color. Publico para poder probarlo. */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Dano")
	void Configurar(float Cantidad, float MultiplicadorZona, bool bMortal);

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Space Mount|Dano")
	TObjectPtr<UWidgetComponent> Lienzo;

	/** El widget que pinta la cifra. Sin el no se ve nada. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Dano")
	TSubclassOf<UDamageNumberWidget> ClaseWidget;

	/** Lo que mide el widget, en pixeles. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Dano")
	FVector2D TamanyoLienzo = FVector2D(200.0f, 80.0f);

	/** Lo que dura en pantalla. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Dano", meta = (ClampMin = "0.1", Units = "Seconds"))
	float Duracion = 0.85f;

	/** Lo que sube, en cm por segundo. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Dano", meta = (ClampMin = "0.0"))
	float Subida = 110.0f;

	/**
	 * Cuanto se aparta al azar a los lados al nacer, en cm.
	 *
	 * Sin esto, una rafaga a la misma zona apila cinco numeros en el mismo
	 * pixel y se lee uno solo. Con la deriva, cada tiro deja su cifra.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Dano", meta = (ClampMin = "0.0"))
	float Deriva = 18.0f;

	/** Fraccion final del tiempo en la que se desvanece. 0,45 = el 45% final. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Dano", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FraccionDesvanecido = 0.45f;

	/** Por encima de este multiplicador el numero sale en ambar. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Dano", meta = (ClampMin = "1.0"))
	float UmbralCritico = 1.5f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Dano")
	FLinearColor ColorNormal = FLinearColor(1.0f, 1.0f, 1.0f, 1.0f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Dano")
	FLinearColor ColorCritico = FLinearColor(1.0f, 0.72f, 0.18f, 1.0f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Dano")
	FLinearColor ColorMortal = FLinearColor(1.0f, 0.22f, 0.16f, 1.0f);

	/** Alto del texto en el mundo. Un critico sale un 35% mas grande. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Dano", meta = (ClampMin = "1.0"))
	float Tamanyo = 26.0f;

	/**
	 * Gira el texto media vuelta para que se lea de frente.
	 *
	 * El UTextRenderComponent no se mira a la camara solo, y hacia donde cae
	 * su cara legible depende del eje que se le ponga. Esto es el interruptor
	 * para corregirlo si sale del reves, en vez de adivinar el signo.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Dano")
	bool bMediaVuelta = true;

private:
	/** Mira el texto a la camara del jugador. */
	bool DelanteDeLaCamara() const;

	float Vivido = 0.0f;

	FLinearColor ColorBase = FLinearColor::White;
};
