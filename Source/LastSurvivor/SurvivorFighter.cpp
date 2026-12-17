#include "SurvivorCampaign.h"

#include "AIController.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Animation/BlendSpace.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/DamageEvents.h"
#include "Engine/LocalPlayer.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
ASurvivorMode* Mission(const AActor& Actor)
{
    return Actor.GetWorld()->GetAuthGameMode<ASurvivorMode>();
}

constexpr float AimFov = 56;
constexpr float NormalFov = 86;
constexpr int32 MaxReserve = 1200;
constexpr int32 MaxMedicine = 8;
}

USurvivorArsenal::USurvivorArsenal()
{
    auto Add = [this](const TCHAR* Name, float Damage, int32 Capacity, float Interval, float Range,
                      float Spread, float Reload, int32 Pellets, bool bAutomatic)
    {
        auto& Weapon = Weapons.AddDefaulted_GetRef();
        Weapon.Name = Name;
        Weapon.Damage = Damage;
        Weapon.Magazine = Capacity;
        Weapon.Interval = Interval;
        Weapon.Range = Range;
        Weapon.Spread = Spread;
        Weapon.ReloadSeconds = Reload;
        Weapon.Pellets = Pellets;
        Weapon.bAutomatic = bAutomatic;
    };
    Add(TEXT("Assault Rifle"), 28, 30, .136f, 10000, .72f, 1.55f, 1, true);
    Add(TEXT("SMG"), 18, 35, .084f, 6200, 1.3f, 1.3f, 1, true);
    Add(TEXT("Shotgun"), 75, 8, .65f, 3900, 3.7f, 2.1f, 8, false);
    Add(TEXT("Sniper Rifle"), 90, 5, 1.13f, 16500, .15f, 2.3f, 1, false);
    Add(TEXT("Pistol"), 20, 12, .28f, 5900, .8f, 1.1f, 1, false);
    Add(TEXT("Light Machine Gun"), 32, 75, .109f, 10500, 1.2f, 3.1f, 1, true);
}

ASurvivorFighter::ASurvivorFighter()
{
    GetCapsuleComponent()->InitCapsuleSize(42, 94);
    GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
    GetMesh()->SetRelativeLocationAndRotation(FVector(0, 0, -94), FRotator(0, -90, 0));
    GetMesh()->SetCollisionProfileName(TEXT("NoCollision"));
    static ConstructorHelpers::FObjectFinder<USkeletalMesh> Manny(
        TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
    if (Manny.Succeeded()) GetMesh()->SetSkeletalMeshAsset(Manny.Object);
    static ConstructorHelpers::FObjectFinder<UBlendSpace> Movement(
        TEXT("/Game/Characters/Mannequins/Anims/Unarmed/BS_Idle_Walk_Run.BS_Idle_Walk_Run"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> Death(
        TEXT("/Game/Characters/Mannequins/Anims/Death/MM_Death_Back_01.MM_Death_Back_01"));
    if (Movement.Succeeded()) Locomotion = Movement.Object;
    if (Death.Succeeded()) DeathAnimation = Death.Object;
    static ConstructorHelpers::FObjectFinder<USoundBase> Shot(TEXT("/Game/LastSurvivor/Audio/S_Shot.S_Shot"));
    static ConstructorHelpers::FObjectFinder<USoundBase> Heavy(TEXT("/Game/LastSurvivor/Audio/S_HeavyShot.S_HeavyShot"));
    static ConstructorHelpers::FObjectFinder<USoundBase> Loading(TEXT("/Game/LastSurvivor/Audio/S_Reload.S_Reload"));
    static ConstructorHelpers::FObjectFinder<USoundBase> Step(TEXT("/Game/LastSurvivor/Audio/S_Step.S_Step"));
    static ConstructorHelpers::FObjectFinder<USoundBase> Warning(TEXT("/Game/LastSurvivor/Audio/S_BossWarning.S_BossWarning"));
    ShotCue = Shot.Object;
    HeavyShotCue = Heavy.Object;
    ReloadCue = Loading.Object;
    FootstepCue = Step.Object;
    WarningCue = Warning.Object;
    SpatialAudio = CreateDefaultSubobject<USoundAttenuation>(TEXT("CombatDistanceFalloff"));
    SpatialAudio->Attenuation.AttenuationShapeExtents = FVector(440, 0, 0);
    SpatialAudio->Attenuation.FalloffDistance = 6200;

    WeaponVisual = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WeaponVisual"));
    WeaponVisual->SetupAttachment(GetMesh(), TEXT("hand_r"));
    WeaponVisual->SetRelativeScale3D(FVector(.42, .085, .13));
    WeaponVisual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (Cube.Succeeded()) WeaponVisual->SetStaticMesh(Cube.Object);

    GetCharacterMovement()->MaxAcceleration = 1400;
    GetCharacterMovement()->BrakingDecelerationWalking = 1750;
    GetCharacterMovement()->RotationRate = FRotator(0, 550, 0);
    GetCharacterMovement()->bOrientRotationToMovement = true;
}

void ASurvivorFighter::BeginPlay()
{
    Super::BeginPlay();
    EquipVisual();
    if (Locomotion) GetMesh()->PlayAnimation(Locomotion, true);
}

void ASurvivorFighter::Tick(float Delta)
{
    Super::Tick(Delta);
    if (Health <= 0) return;
    const float Speed = GetVelocity().Size2D();
    if (Locomotion)
        if (auto* Instance = GetMesh()->GetSingleNodeInstance())
            Instance->SetBlendSpacePosition(FVector(Speed, 0, 0));
    const float Now = GetWorld()->GetTimeSeconds();
    if (Now >= FootstepAt && Speed > 85 && GetCharacterMovement()->IsMovingOnGround())
    {
        FootstepAt = Now + FMath::GetMappedRangeValueClamped(FVector2D(85, 740), FVector2D(.63, .28), Speed);
        const auto* Mode = Mission(*this);
        const float Pitch = Mode && Mode->Round == 3 ? .81f : Mode && Mode->Round == 2 ? .92f : 1.1f;
        PlayAtPosition(FootstepCue, GetActorLocation(), bIsCrouched ? .22f : .62f, Pitch * FMath::FRandRange(.92f, 1.08f));
    }
}

void ASurvivorFighter::PlayAtPosition(USoundBase* Sound, FVector Position, float Volume, float Pitch) const
{
    if (Sound)
        UGameplayStatics::PlaySoundAtLocation(this, Sound, Position, FRotator::ZeroRotator,
            Volume, Pitch, 0, SpatialAudio);
}

void ASurvivorFighter::EquipVisual()
{
    WeaponVisual->SetVisibility(GetMesh()->GetSkeletalMeshAsset() != nullptr);
}

float ASurvivorFighter::TakeDamage(float Damage, const FDamageEvent&, AController*, AActor* Causer)
{
    if (Damage <= 0 || Health <= 0) return 0;

    const float Soaked = FMath::Min(Armor, Damage * .62f);
    const float Lost = FMath::Min(Health, Damage - Soaked);
    Armor -= Soaked;
    Health -= Lost;
    OnDamageTaken(Lost + Soaked, Causer);
    if (Health <= 0)
    {
        GetCharacterMovement()->DisableMovement();
        GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        WeaponVisual->SetVisibility(false);
        if (DeathAnimation) GetMesh()->PlayAnimation(DeathAnimation, false);
        OnKilled();
    }
    return Lost + Soaked;
}

void ASurvivorFighter::OnDamageTaken(float, AActor*) {}
void ASurvivorFighter::OnKilled() {}

ASurvivorPlayer::ASurvivorPlayer()
{
    PrimaryActorTick.bCanEverTick = true;
    bUseControllerRotationYaw = true;
    GetCharacterMovement()->bOrientRotationToMovement = false;
    GetCharacterMovement()->GetNavAgentPropertiesRef().bCanCrouch = true;
    GetCharacterMovement()->SetCrouchedHalfHeight(55);
    GetCharacterMovement()->JumpZVelocity = 460;
    GetCharacterMovement()->AirControl = .3f;
    Arm = CreateDefaultSubobject<USpringArmComponent>(TEXT("ShoulderArm"));
    Arm->SetupAttachment(RootComponent);
    Arm->TargetArmLength = 335;
    Arm->SocketOffset = FVector(0, 62, 68);
    Arm->bUsePawnControlRotation = true;
    Arm->bEnableCameraLag = true;
    Arm->CameraLagSpeed = 15;
    Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("ShoulderCamera"));
    Camera->SetupAttachment(Arm, USpringArmComponent::SocketName);
    Camera->SetFieldOfView(NormalFov);
    static ConstructorHelpers::FObjectFinder<USoundBase> Heartbeat(TEXT("/Game/LastSurvivor/Audio/S_Heartbeat.S_Heartbeat"));
    static ConstructorHelpers::FObjectFinder<USoundBase> Hit(TEXT("/Game/LastSurvivor/Audio/S_Hit.S_Hit"));
    HeartbeatCue = Heartbeat.Object;
    HitCue = Hit.Object;
}

void ASurvivorPlayer::BeginPlay()
{
    Super::BeginPlay();
    Armor = 60;
}

void ASurvivorPlayer::SetupPlayerInputComponent(UInputComponent* Input)
{
    Super::SetupPlayerInputComponent(Input);
    if (auto* Enhanced = Cast<UEnhancedInputComponent>(Input))
    {
        Mapping = NewObject<UInputMappingContext>(this);
        auto MakeAction = [this](EInputActionValueType Type)
        {
            auto* Action = NewObject<UInputAction>(this);
            Action->ValueType = Type;
            Actions.Add(Action);
            return Action;
        };
        auto* MoveAction = MakeAction(EInputActionValueType::Axis2D);
        for (const FKey& Key : {EKeys::W, EKeys::A, EKeys::S, EKeys::D})
        {
            auto& KeyMapping = Mapping->MapKey(MoveAction, Key);
            if (Key == EKeys::A || Key == EKeys::S)
                KeyMapping.Modifiers.Add(NewObject<UInputModifierNegate>(Mapping));
            if (Key == EKeys::W || Key == EKeys::S)
            {
                auto* Swizzle = NewObject<UInputModifierSwizzleAxis>(Mapping);
                Swizzle->Order = EInputAxisSwizzle::YXZ;
                KeyMapping.Modifiers.Add(Swizzle);
            }
        }
        auto* LookAction = MakeAction(EInputActionValueType::Axis2D);
        Mapping->MapKey(LookAction, EKeys::Mouse2D);
        Enhanced->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ASurvivorPlayer::Move);
        Enhanced->BindAction(LookAction, ETriggerEvent::Triggered, this, &ASurvivorPlayer::Look);
        if (const auto* PC = GetController<APlayerController>())
            if (auto* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
                Subsystem->AddMappingContext(Mapping, 0);
    }

    Input->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &ASurvivorPlayer::FirePressed);
    Input->BindKey(EKeys::LeftMouseButton, IE_Released, this, &ASurvivorPlayer::FireReleased);
    Input->BindKey(EKeys::RightMouseButton, IE_Pressed, this, &ASurvivorPlayer::AimPressed);
    Input->BindKey(EKeys::RightMouseButton, IE_Released, this, &ASurvivorPlayer::AimReleased);
    Input->BindKey(EKeys::LeftShift, IE_Pressed, this, &ASurvivorPlayer::SprintPressed);
    Input->BindKey(EKeys::LeftShift, IE_Released, this, &ASurvivorPlayer::SprintReleased);
    Input->BindKey(EKeys::SpaceBar, IE_Pressed, this, &ASurvivorPlayer::JumpPressed);
    Input->BindKey(EKeys::SpaceBar, IE_Released, this, &ACharacter::StopJumping);
    Input->BindKey(EKeys::C, IE_Pressed, this, &ASurvivorPlayer::ToggleCrouch);
    Input->BindKey(EKeys::Z, IE_Pressed, this, &ASurvivorPlayer::ToggleProne);
    Input->BindKey(EKeys::R, IE_Pressed, this, &ASurvivorPlayer::Reload);
    Input->BindKey(EKeys::H, IE_Pressed, this, &ASurvivorPlayer::Heal);
    Input->BindKey(EKeys::F, IE_Pressed, this, &ASurvivorPlayer::Interact);
    Input->BindKey(EKeys::One, IE_Pressed, this, &ASurvivorPlayer::SlotOne);
    Input->BindKey(EKeys::Two, IE_Pressed, this, &ASurvivorPlayer::SlotTwo);
    Input->BindKey(EKeys::Three, IE_Pressed, this, &ASurvivorPlayer::SlotThree);
}

bool ASurvivorPlayer::CanPlay() const
{
    const auto* Mode = Mission(*this);
    return Health > 0 && Mode && Mode->Screen == ESurvivorScreen::Playing;
}

void ASurvivorPlayer::Move(const FInputActionValue& Value)
{
    if (!CanPlay()) return;
    const FVector2D Axis = Value.Get<FVector2D>().GetClampedToMaxSize(1);
    const FRotationMatrix Rotation(FRotator(0, GetControlRotation().Yaw, 0));
    AddMovementInput(Rotation.GetUnitAxis(EAxis::X), Axis.Y);
    AddMovementInput(Rotation.GetUnitAxis(EAxis::Y), Axis.X);
}

void ASurvivorPlayer::Look(const FInputActionValue& Value)
{
    if (!CanPlay()) return;
    const FVector2D Delta = Value.Get<FVector2D>();
    const float Speed = bAim ? .58f : .93f;
    AddControllerYawInput(Delta.X * Speed);
    AddControllerPitchInput(-Delta.Y * Speed);
}

void ASurvivorPlayer::Tick(float Delta)
{
    Super::Tick(Delta);
    if (!CanPlay())
    {
        bTrigger = bAim = bSprint = false;
        return;
    }

    const float Now = GetWorld()->GetTimeSeconds();
    if (Health < 27 && HeartbeatCue && Now >= NextHeartbeat)
    {
        UGameplayStatics::PlaySound2D(this, HeartbeatCue, .75f);
        NextHeartbeat = Now + .76f;
    }
    const bool bRunning = bSprint && !bIsCrouched && !bAim && Stamina > 0 && GetVelocity().SizeSquared2D() > 10000;
    Stamina = FMath::Clamp(Stamina + Delta * (bRunning ? -24.f : 17.f), 0.f, 100.f);
    if (Stamina == 0) bSprint = false;
    GetCharacterMovement()->MaxWalkSpeed = bRunning ? 740 : (bAim ? 290 : 460);
    GetCharacterMovement()->MaxWalkSpeedCrouched = bProne ? 112 : 215;
    Arm->TargetArmLength = FMath::FInterpTo(Arm->TargetArmLength, bAim ? 200 : 335, Delta, 11);
    Camera->SetFieldOfView(FMath::FInterpTo(Camera->FieldOfView, bAim ? AimFov : NormalFov, Delta, 13));

    if (ReloadUntil > 0 && Now >= ReloadUntil)
    {
        const int32 Refill = FMath::Min(Weapon().Magazine - Magazines[Slot], Reserve);
        Magazines[Slot] += Refill;
        Reserve -= Refill;
        ReloadUntil = 0;
    }
    if (HealUntil > 0 && (bRunning || Now >= HealUntil))
    {
        if (!bRunning)
        {
            static constexpr float Recovery[] = {15, 50, 100, 0};
            if (SelectedMedicine == 3) Stamina = 100;
            else Health = FMath::Min(MaxHealth, Health + Recovery[SelectedMedicine]);
            --Medicine[SelectedMedicine];
            ++Mission(*this)->Stats->Treatments;
        }
        HealUntil = 0;
    }
    if (bTrigger && Weapon().bAutomatic) Fire();
}

const FSurvivorWeapon& ASurvivorPlayer::Weapon() const { return Mission(*this)->Weapon(Loadout[Slot]); }

void ASurvivorPlayer::FirePressed() { bTrigger = CanPlay(); if (bTrigger) Fire(); }
void ASurvivorPlayer::FireReleased() { bTrigger = false; }
void ASurvivorPlayer::AimPressed() { bAim = CanPlay(); }
void ASurvivorPlayer::AimReleased() { bAim = false; }
void ASurvivorPlayer::SprintPressed() { bSprint = CanPlay() && Stamina > 10; }
void ASurvivorPlayer::SprintReleased() { bSprint = false; }

void ASurvivorPlayer::JumpPressed()
{
    if (CanPlay() && !bProne && HealUntil == 0) Jump();
}

void ASurvivorPlayer::ResetCombatInput()
{
    bTrigger = bAim = bSprint = false;
    StopJumping();
    ConsumeMovementInputVector();
    GetCharacterMovement()->StopMovementImmediately();
}

void ASurvivorPlayer::ToggleCrouch()
{
    if (!CanPlay()) return;
    bProne = false;
    if (bIsCrouched) UnCrouch(); else Crouch();
}

void ASurvivorPlayer::ToggleProne()
{
    if (!CanPlay()) return;
    bProne = !bProne;
    if (bProne) Crouch(); else UnCrouch();
}

void ASurvivorPlayer::Fire()
{
    auto* Mode = Mission(*this);
    const float Now = GetWorld()->GetTimeSeconds();
    if (!CanPlay() || Now < NextShot || ReloadUntil > 0 || HealUntil > 0 || Magazines[Slot] < 1) return;
    if (bSprint && Stamina > 0 && GetVelocity().SizeSquared2D() > FMath::Square(500.f)) return;
    const auto& Data = Weapon();
    --Magazines[Slot];
    ++Mode->Stats->Shots;
    NextShot = Now + FMath::Max(.05f, Data.Interval);
    Mode->Gunfire(GetActorLocation());

    const FVector Eye = Camera->GetComponentLocation();
    const FVector Muzzle = GetActorLocation() + GetActorForwardVector() * 52 + FVector(0, 0, bIsCrouched ? 27 : 51);
    PlayAtPosition(Data.Damage >= 70 ? HeavyShotCue : ShotCue, Muzzle, .95f, FMath::FRandRange(.94f, 1.08f));
    const float Cone = FMath::DegreesToRadians(Data.Spread * (bAim ? .44f : 1.f) *
        (GetVelocity().SizeSquared2D() > 12000 ? 1.55f : 1.f));
    const int32 Pellets = FMath::Max(1, Data.Pellets);
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(SurvivorShot), true, this);
    bool bHitEnemy = false;
    for (int32 Pellet = 0; Pellet < Pellets; ++Pellet)
    {
        const FVector Direction = FMath::VRandCone(Camera->GetForwardVector(), Cone);
        FHitResult Sight, Impact;
        const FVector Far = Eye + Direction * Data.Range;
        GetWorld()->LineTraceSingleByChannel(Sight, Eye, Far, ECC_Visibility, Query);
        const FVector Goal = Sight.bBlockingHit ? Sight.ImpactPoint + Direction * 5 : Far;
        GetWorld()->LineTraceSingleByChannel(Impact, Muzzle, Goal, ECC_Visibility, Query);
        if (auto* Enemy = Cast<ASurvivorEnemy>(Impact.GetActor()))
        {
            const float Applied = UGameplayStatics::ApplyPointDamage(Enemy, Data.Damage / Pellets,
                Direction, Impact, GetController(), this, nullptr);
            bHitEnemy |= Applied > 0;
            Mode->Stats->DamageDealt += Applied;
        }
        if (Pellet == 0)
            DrawDebugLine(GetWorld(), Muzzle, Impact.bBlockingHit ? Impact.ImpactPoint : Goal, FColor(250, 177, 75), false, .055f, 0, 1.4f);
    }
    if (bHitEnemy) ++Mode->Stats->Hits;
    AddControllerPitchInput(bAim ? -.24f : -.54f);
}

void ASurvivorPlayer::Reload()
{
    if (CanPlay() && ReloadUntil == 0 && HealUntil == 0 && Reserve > 0 && Magazines[Slot] < Weapon().Magazine)
    {
        ReloadUntil = GetWorld()->GetTimeSeconds() + Weapon().ReloadSeconds;
        PlayAtPosition(ReloadCue, GetActorLocation(), .7f);
    }
}

void ASurvivorPlayer::Heal()
{
    if (!CanPlay() || HealUntil > 0 || ReloadUntil > 0 || Medicine[SelectedMedicine] <= 0) return;
    if (SelectedMedicine == 3 ? Stamina >= 99 : Health >= MaxHealth) return;
    static constexpr float Times[] = {1.4f, 2.4f, 3.25f, 1.05f};
    HealUntil = GetWorld()->GetTimeSeconds() + Times[SelectedMedicine];
}

void ASurvivorPlayer::Interact() { if (CanPlay()) Mission(*this)->Interact(*this); }

void ASurvivorPlayer::ChooseSlot(int32 NewSlot)
{
    if (!CanPlay() || HealUntil > 0 || NewSlot == Slot || !Loadout.IsValidIndex(NewSlot)) return;
    ReloadUntil = 0;
    Slot = NewSlot;
    NextShot = FMath::Max(NextShot, GetWorld()->GetTimeSeconds() + .22f);
}

void ASurvivorPlayer::OnDamageTaken(float Amount, AActor*)
{
    HealUntil = 0;
    LastHit = GetWorld()->GetTimeSeconds();
    if (HitCue) UGameplayStatics::PlaySound2D(this, HitCue, .7f);
    if (auto* Mode = Mission(*this)) Mode->Stats->DamageReceived += Amount;
}

void ASurvivorPlayer::OnKilled() { if (auto* Mode = Mission(*this)) Mode->PlayerKilled(); }

bool ASurvivorPlayer::AcceptLoot(ESurvivorLoot Kind, int32 Quantity)
{
    if (!CanPlay() || Quantity < 0 || (Kind != ESurvivorLoot::Weapon && Quantity == 0)) return false;
    if (Kind == ESurvivorLoot::Ammo)
    {
        if (Reserve >= MaxReserve) return false;
        Reserve = FMath::Min(MaxReserve, Reserve + Quantity);
    }
    else if (Kind == ESurvivorLoot::Armor)
    {
        if (Armor >= 100) return false;
        Armor = FMath::Min(100.f, Armor + Quantity);
    }
    else if (Kind == ESurvivorLoot::Weapon)
    {
        if (Quantity >= GetDefault<USurvivorArsenal>()->Weapons.Num()) return false;
        const int32 TargetSlot = Slot == 2 ? 0 : Slot;
        if (Loadout.Contains(Quantity) || HealUntil > 0 || ReloadUntil > 0) return false;
        // Refuse a swap that would discard rounds from a larger magazine.
        const int32 Total = Reserve + Magazines[TargetSlot];
        const int32 Loaded = FMath::Min(Total, Mission(*this)->Weapon(Quantity).Magazine);
        if (Total - Loaded > MaxReserve) return false;
        Loadout[TargetSlot] = Quantity;
        Magazines[TargetSlot] = Loaded;
        Reserve = Total - Loaded;
        Slot = TargetSlot;
    }
    else
    {
        const int32 Index = static_cast<int32>(Kind) - static_cast<int32>(ESurvivorLoot::Bandage);
        if (!Medicine.IsValidIndex(Index)) return false;
        if (Medicine[Index] >= MaxMedicine) return false;
        Medicine[Index] = FMath::Min(MaxMedicine, Medicine[Index] + Quantity);
    }
    return true;
}

void ASurvivorPlayer::ApplyCheckpoint(const USurvivorCheckpoint& Save)
{
    if (Save.Loadout.Num() == 3 && Save.Magazines.Num() == 3)
    {
        Loadout = Save.Loadout;
        Magazines = Save.Magazines;
    }
    for (int32 Index = 0; Index < Loadout.Num(); ++Index)
    {
        const int32 WeaponCount = GetDefault<USurvivorArsenal>()->Weapons.Num();
        Loadout[Index] = FMath::Clamp(Loadout[Index], 0, WeaponCount - 1);
        Magazines[Index] = FMath::Clamp(Magazines[Index], 0, Mission(*this)->Weapon(Loadout[Index]).Magazine);
    }
    Slot = Loadout.IsValidIndex(Save.EquippedSlot) ? Save.EquippedSlot : 0;
    if (Save.Medicine.Num() == 4) Medicine = Save.Medicine;
    for (int32& Count : Medicine) Count = FMath::Clamp(Count, 0, MaxMedicine);
    Reserve = FMath::Clamp(Save.Ammo, 0, MaxReserve);
    Armor = FMath::Clamp(Save.Armor, 0.f, 100.f);
    SelectedMedicine = Medicine[2] > 0 ? 2 : (Medicine[1] > 0 ? 1 : 0);
}

void ASurvivorPlayer::WriteCheckpoint(USurvivorCheckpoint& Save) const
{
    Save.Loadout = Loadout;
    Save.Magazines = Magazines;
    Save.EquippedSlot = Slot;
    Save.Ammo = Reserve;
    Save.Medicine = Medicine;
    Save.Armor = Armor;
}
