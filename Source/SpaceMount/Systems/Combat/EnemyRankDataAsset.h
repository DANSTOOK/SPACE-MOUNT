// Space Mount - Systems/Combat

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "EnemyRankDataAsset.generated.h"

class AActor;
class UDamageType;

#if WITH_EDITOR
class FDataValidationContext;
#endif

/**
 * La jerarquia de la BRP. Los nombres son los del rango, no los del personaje
 * que lo lleva: ni la IA ni los materiales pueden depender de un nombre propio.
 */
UENUM(BlueprintType)
enum class ERankBRP : uint8
{
	Rekrut          UMETA(DisplayName = "Rekrut"),
	Unteroffizier   UMETA(DisplayName = "Unteroffizier"),
	Feldwebel       UMETA(DisplayName = "Feldwebel"),
	Wissenschaftler UMETA(DisplayName = "Wissenschaftler"),
	Kommandant      UMETA(DisplayName = "Kommandant"),
	Direktor        UMETA(DisplayName = "Direktor"),
	Versuchsobjekt  UMETA(DisplayName = "Versuchsobjekt")
};

/**
 * Todo lo que distingue a un rango de otro. Un Data Asset por rango
 * (DA_Rank_Rekrut, DA_Rank_Feldwebel...): los humanos comparten una sola malla
 * de uniforme, asi que configurar un enemigo nuevo es elegir uno de estos en el
 * editor y nada mas.
 *
 * Valores sugeridos. Son un punto de partida para ajustar jugando, no medidas:
 * solo los del Rekrut son los que el maniqui ya lleva hoy.
 *
 * Rango           | Color del buho (lineal) | Hombrera | Vida | Escudo | Dano
 * Rekrut          | 0.45, 0.46, 0.48 gris   | no       |   60 |      0 | Laser
 * Unteroffizier   | 0.02, 0.65, 0.90 cian   | si       |   75 |      0 | Laser
 * Feldwebel       | 1.00, 0.32, 0.01 ambar  | si       |  150 |     75 | Laser
 * Wissenschaftler | 0.02, 0.72, 0.22 esmer. | si       |   90 |     50 | Laser
 * Kommandant      | 0.70, 0.01, 0.04 carmes | si       |  300 |    100 | Thermal
 * Direktor        | 1.00, 0.66, 0.12 dorado | si       |  800 |    250 | Laser
 * Versuchsobjekt  | 0.55, 0.02, 0.85 violeta| si       | 1000 |    200 | Psychic
 *
 * Rango           | Arma                     | Vista | Pierde | Cadencia | Distancia
 * Rekrut          | BP_Weapon_EnemyLaser     |  1100 |   1400 |      1.8 |       700
 * Unteroffizier   | BP_Weapon_Carabina       |  1800 |   2300 |      3.0 |      1200
 * Feldwebel       | BP_Weapon_Avispa         |  1200 |   1600 |      0.8 |       450
 * Wissenschaftler | BP_Weapon_EnemyLaser     |  1400 |   1800 |      2.4 |       900
 * Kommandant      | BP_Weapon_Disgregador    |  1600 |   2100 |      1.6 |       600
 * Direktor        | BP_Weapon_Carabina       |  2000 |   2600 |      1.4 |       900
 * Versuchsobjekt  | BP_Weapon_Disgregador    |  2000 |   2600 |      1.4 |       800
 *
 * Distancias en cm y cadencia en segundos entre disparos.
 *
 * OJO con las armas: la Carabina, la Avispa y el Disgregador estan ajustadas
 * para el JUGADOR (sin apenas dispersion, mucho dano y con numeros de dano). En
 * manos de un enemigo conviene un Blueprint hijo de cada una, como ya es
 * BP_Weapon_EnemyLaser, con mas cono, menos dano y sin numeros.
 */
UCLASS(BlueprintType, meta = (DisplayName = "Enemy Rank Data Asset"))
class SPACEMOUNT_API UEnemyRankDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identidad", meta = (DisplayPriority = "1"))
	ERankBRP Rank = ERankBRP::Rekrut;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identidad", meta = (DisplayPriority = "2"))
	FText DisplayName;

	/**
	 * Emisivo del buho (pecho y hombro) y de las tiras LED del cuello. El rango
	 * no se modela, se lee: este color va a un Material Instance.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Presentacion")
	FLinearColor RankColor = FLinearColor(0.45f, 0.46f, 0.48f, 1.0f);

	/** La hombrera modular que se anade conforme sube el rango. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Presentacion")
	bool bHasShoulderArmor = false;

	/** Vida maxima. Sustituye a la que traiga el componente del enemigo. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Resistencia", meta = (ClampMin = "1.0"))
	float BaseHealth = 60.0f;

	/**
	 * Escudo. Todavia no lo consume nadie: cuando exista va en UHealthComponent
	 * y no en el enemigo, para que el dano siga pasando por un solo sitio.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Resistencia", meta = (ClampMin = "0.0"))
	float BaseShield = 0.0f;

	/**
	 * Tipo de dano del rango. Hoy el dano lo decide el arma (DamageTypeClass);
	 * esto queda para los poderes y escudos del capitulo 2.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combate")
	TSubclassOf<UDamageType> PrimaryDamageType;

	/**
	 * El arma que lleva este rango. Tiene que ser hija de AWeaponBase. Vacio =
	 * la que traiga el Blueprint del enemigo.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combate")
	TSoftClassPtr<AActor> WeaponActorClass;

	/** Hasta donde te ve. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "IA", meta = (ClampMin = "100.0", Units = "Centimeters"))
	float SightRadius = 1100.0f;

	/** Siempre mayor que SightRadius, o entrarias y saldrias de la vista en el borde. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "IA", meta = (ClampMin = "100.0", Units = "Centimeters"))
	float LoseSightRadius = 1400.0f;

	/** Segundos entre disparos. El arma tiene ademas su propia cadencia. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "IA", meta = (ClampMin = "0.1", Units = "Seconds"))
	float FireInterval = 1.8f;

	/** A que distancia se planta al verte. Mas lejos que esto, avanza. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "IA", meta = (ClampMin = "100.0", Units = "Centimeters"))
	float CombatDistance = 700.0f;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};
