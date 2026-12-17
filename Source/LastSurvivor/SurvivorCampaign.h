#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SaveGame.h"
#include "SurvivorCampaign.generated.h"

class UCameraComponent;
class USpringArmComponent;
class AStaticMeshActor;
class UInputAction;
class UInputMappingContext;
class UBlendSpace;
class UAnimSequence;
class UStaticMeshComponent;
class USoundBase;
class USoundAttenuation;
struct FInputActionValue;

USTRUCT(BlueprintType)
struct FSurvivorWeapon
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly) FName Name;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="1")) float Damage = 28;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="1")) int32 Magazine = 30;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.05")) float Interval = .14f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) float Range = 9000;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) float Spread = 1.2f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) float ReloadSeconds = 1.65f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="1")) int32 Pellets = 1;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bAutomatic = true;
};

UCLASS(BlueprintType)
class LASTSURVIVOR_API USurvivorArsenal : public UDataAsset
{
    GENERATED_BODY()
public:
    USurvivorArsenal();
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TArray<FSurvivorWeapon> Weapons;
};

UCLASS()
class LASTSURVIVOR_API USurvivorCheckpoint : public USaveGame
{
    GENERATED_BODY()
public:
    UPROPERTY() int32 Round = 1;
    UPROPERTY() TArray<int32> Loadout = {0, 1, 4};
    UPROPERTY() TArray<int32> Magazines = {30, 35, 12};
    UPROPERTY() int32 EquippedSlot = 0;
    UPROPERTY() int32 Ammo = 420;
    UPROPERTY() TArray<int32> Medicine = {2, 1, 1, 1};
    UPROPERTY() float Armor = 60;
    UPROPERTY() int32 Eliminations = 0;
    UPROPERTY() int32 Shots = 0;
    UPROPERTY() int32 Hits = 0;
    UPROPERTY() int32 Treatments = 0;
    UPROPERTY() float DamageDealt = 0;
    UPROPERTY() float DamageReceived = 0;
    UPROPERTY() float Elapsed = 0;
    UPROPERTY() bool bComplete = false;
    UPROPERTY() int32 BestScore = 0;
};

enum class ESurvivorScreen : uint8 { Menu, Intro, Playing, Paused, Inventory, Controls, Settings, Dead, Victory };
enum class ESurvivorLoot : uint8 { Ammo, Bandage, FirstAid, Medikit, Energy, Armor, Weapon };

UCLASS()
class LASTSURVIVOR_API ASurvivorFighter : public ACharacter
{
    GENERATED_BODY()
public:
    ASurvivorFighter();
    virtual void BeginPlay() override;
    virtual void Tick(float Delta) override;
    virtual float TakeDamage(float Damage, const FDamageEvent& Event, AController* InstigatorController, AActor* Causer) override;
    float Health = 100;
    float MaxHealth = 100;
    float Armor = 0;
    void EquipVisual();
protected:
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> WeaponVisual;
    UPROPERTY() TObjectPtr<UBlendSpace> Locomotion;
    UPROPERTY() TObjectPtr<UAnimSequence> DeathAnimation;
    UPROPERTY() TObjectPtr<USoundBase> ShotCue;
    UPROPERTY() TObjectPtr<USoundBase> HeavyShotCue;
    UPROPERTY() TObjectPtr<USoundBase> ReloadCue;
    UPROPERTY() TObjectPtr<USoundBase> WarningCue;
    UPROPERTY() TObjectPtr<USoundAttenuation> SpatialAudio;
    void PlayAtPosition(USoundBase* Sound, FVector Position, float Volume = 1, float Pitch = 1) const;
    virtual void OnDamageTaken(float Amount, AActor* Causer);
    virtual void OnKilled();
private:
    UPROPERTY() TObjectPtr<USoundBase> FootstepCue;
    float FootstepAt = 0;
};

UCLASS()
class LASTSURVIVOR_API ASurvivorPlayer : public ASurvivorFighter
{
    GENERATED_BODY()
public:
    ASurvivorPlayer();
    virtual void BeginPlay() override;
    virtual void Tick(float Delta) override;
    virtual void SetupPlayerInputComponent(UInputComponent* Input) override;
    void ApplyCheckpoint(const USurvivorCheckpoint& Save);
    void WriteCheckpoint(USurvivorCheckpoint& Save) const;
    const FSurvivorWeapon& Weapon() const;
    float Stamina = 100;
    int32 Reserve = 420;
    int32 Slot = 0;
    int32 SelectedMedicine = 2;
    TArray<int32> Loadout{0, 1, 4};
    TArray<int32> Magazines{30, 35, 12};
    TArray<int32> Medicine{2, 1, 1, 1};
    float ReloadUntil = 0;
    float HealUntil = 0;
    float LastHit = -10;
    float NextShot = 0;
    bool bAim = false;
    bool AcceptLoot(ESurvivorLoot Kind, int32 Quantity);
    void ResetCombatInput();
protected:
    void OnDamageTaken(float Amount, AActor* Causer) override;
    void OnKilled() override;
private:
    UPROPERTY(VisibleAnywhere) TObjectPtr<USpringArmComponent> Arm;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UCameraComponent> Camera;
    UPROPERTY(Transient) TObjectPtr<UInputMappingContext> Mapping;
    UPROPERTY(Transient) TArray<TObjectPtr<UInputAction>> Actions;
    UPROPERTY() TObjectPtr<USoundBase> HeartbeatCue;
    UPROPERTY() TObjectPtr<USoundBase> HitCue;
    float NextHeartbeat = 0;
    void Move(const FInputActionValue& Value);
    void Look(const FInputActionValue& Value);
    void FirePressed();
    void FireReleased();
    void Fire();
    void AimPressed();
    void AimReleased();
    void SprintPressed();
    void SprintReleased();
    void ToggleCrouch();
    void ToggleProne();
    void JumpPressed();
    void Reload();
    void Heal();
    void Interact();
    void ChooseSlot(int32 NewSlot);
    void SlotOne() { ChooseSlot(0); }
    void SlotTwo() { ChooseSlot(1); }
    void SlotThree() { ChooseSlot(2); }
    bool CanPlay() const;
    bool bTrigger = false;
    bool bSprint = false;
    bool bProne = false;
};

UCLASS()
class LASTSURVIVOR_API ASurvivorEnemy : public ASurvivorFighter
{
    GENERATED_BODY()
public:
    ASurvivorEnemy();
    virtual void BeginPlay() override;
    virtual void Tick(float Delta) override;
    void Configure(int32 Type, int32 Round, FVector Home);
    void Hear(FVector Location);
    bool bBoss = false;
    bool bReinforcement = false;
    int32 Phase = 1;
    float FireTelegraph = 0;
protected:
    void OnDamageTaken(float Amount, AActor* Causer) override;
    void OnKilled() override;
private:
    void Think();
    bool SeekReloadCover(const ASurvivorPlayer& Threat);
    void MoveToward(FVector Destination);
    void Shoot(ASurvivorPlayer& Target);
    FVector Anchor = FVector::ZeroVector;
    FVector KnownPosition = FVector::ZeroVector;
    FVector DirectMove = FVector::ZeroVector;
    double MemoryUntil = 0;
    double NextAttack = 0;
    double RecoveryUntil = 0;
    int32 Magazine = 0;
    int32 Archetype = 0;
    int32 Difficulty = 1;
    float AttackDistance = 2200;
    float AttackDamage = 7;
    float Accuracy = .62f;
    float ShotInterval = .85f;
    int32 Capacity = 5;
    bool bAlerted = false;
    FVector PatrolPoint = FVector::ZeroVector;
};

struct FSurvivorPickup
{
    TWeakObjectPtr<AStaticMeshActor> Actor;
    ESurvivorLoot Kind;
    int32 Quantity;
};

UCLASS()
class LASTSURVIVOR_API ASurvivorMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    ASurvivorMode();
    virtual void BeginPlay() override;
    virtual void Tick(float Delta) override;
    UPROPERTY(EditDefaultsOnly, Category="Survivor") TObjectPtr<USurvivorArsenal> Arsenal;
    UPROPERTY(Transient) TObjectPtr<USurvivorCheckpoint> Stats;
    UPROPERTY(Transient) TObjectPtr<ASurvivorEnemy> Boss;
    ESurvivorScreen Screen = ESurvivorScreen::Menu;
    int32 Round = 1;
    int32 Required = 15;
    int32 Defeated = 0;
    int32 Wave = 0;
    int32 Graphics = 2;
    float IntroUntil = 0;
    FVector ExitPoint = FVector::ZeroVector;
    TArray<TWeakObjectPtr<ASurvivorEnemy>> Enemies;
    FText RoundTitle() const;
    FString Objective() const;
    FString Prompt() const;
    void RouteKey(FKey Key);
    void Interact(ASurvivorPlayer& Player);
    void EnemyKilled(const ASurvivorEnemy& Enemy);
    void BossPhase(int32 Phase);
    void Gunfire(FVector Origin);
    void PlayerKilled();
    const FSurvivorWeapon& Weapon(int32 Index) const;
    ASurvivorPlayer* Player() const;
private:
    TArray<FVector> EncounterLocations;
    TArray<FVector> SupplyLocations;
    TArray<FSurvivorPickup> Pickups;
    UPROPERTY() TObjectPtr<USoundBase> VictoryCue;
    FVector BossEntry = FVector::ZeroVector;
    float NextSpawn = 0;
    int32 Spawned = 0;
    int32 WaveGoal = 0;
    ESurvivorScreen SettingsReturn = ESurvivorScreen::Menu;
    bool bBossStarted = false;
    float HazardUntil = 0;
    float NextHazard = 0;
    FVector HazardPoint = FVector::ZeroVector;
    void StartRound();
    void Travel(int32 TargetRound, const FString& Options);
    void SaveNextRound();
    void Director();
    ASurvivorEnemy* SpawnEnemy(FVector Position, int32 Type, bool bIsBoss = false, bool bExtra = false);
    void AddPickup(FVector Position, ESurvivorLoot Type, int32 Quantity);
    const FSurvivorPickup* NearestPickup(FVector From) const;
    void SetScreen(ESurvivorScreen NewScreen);
};

UCLASS()
class LASTSURVIVOR_API ASurvivorController : public APlayerController
{
    GENERATED_BODY()
public:
    virtual bool InputKey(const FInputKeyEventArgs& Params) override;
};

UCLASS()
class LASTSURVIVOR_API ASurvivorHUD : public AHUD
{
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
};
