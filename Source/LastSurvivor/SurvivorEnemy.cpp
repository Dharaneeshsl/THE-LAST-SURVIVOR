#include "SurvivorCampaign.h"

#include "AIController.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "NavigationSystem.h"
#include "Navigation/PathFollowingComponent.h"
#include "TimerManager.h"

ASurvivorEnemy::ASurvivorEnemy()
{
    PrimaryActorTick.bCanEverTick = true;
    AIControllerClass = AAIController::StaticClass();
    AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
}

void ASurvivorEnemy::BeginPlay()
{
    Super::BeginPlay();
    Anchor = GetActorLocation();
    PatrolPoint = Anchor;
    FTimerHandle Thinking;
    GetWorldTimerManager().SetTimer(Thinking, this, &ASurvivorEnemy::Think, .22f, true, FMath::FRandRange(.1f, .4f));
}

void ASurvivorEnemy::Configure(int32 Type, int32 Round, FVector Home)
{
    Archetype = FMath::Clamp(Type, 0, 4);
    Difficulty = FMath::Clamp(Round, 1, 3);
    Anchor = Home;
    PatrolPoint = Home;
    constexpr float HealthByType[] = {100, 78, 155, 88, 132};
    constexpr float SpeedByType[] = {340, 450, 275, 320, 385};
    constexpr float RangeByType[] = {2380, 1650, 2050, 3700, 2650};
    constexpr float DamageByType[] = {7, 5, 9, 14, 8};
    constexpr float CadenceByType[] = {.95f, .58f, 1.02f, 1.7f, .78f};
    constexpr int32 MagByType[] = {6, 8, 10, 3, 7};
    MaxHealth = bBoss ? 5000.f : HealthByType[Archetype] + (Difficulty - 1) * 9;
    Health = MaxHealth;
    Armor = bBoss ? 500.f : (Archetype == 2 ? 65.f : (Archetype == 4 ? 42.f : 0.f));
    GetCharacterMovement()->MaxWalkSpeed = bBoss ? 245.f : SpeedByType[Archetype];
    AttackDistance = bBoss ? 3300.f : RangeByType[Archetype];
    AttackDamage = bBoss ? 26.f : DamageByType[Archetype] + (Difficulty - 1);
    Accuracy = bBoss ? .75f : .49f + Difficulty * .07f + (Archetype == 3 ? .13f : 0.f);
    ShotInterval = bBoss ? 2.4f : CadenceByType[Archetype];
    Capacity = bBoss ? 4 : MagByType[Archetype];
    Magazine = Capacity;
    if (bBoss) SetActorScale3D(FVector(1.85));
}

void ASurvivorEnemy::Hear(FVector Location)
{
    if (Health <= 0 || FVector::DistSquared(GetActorLocation(), Location) > FMath::Square(4100.f)) return;
    bAlerted = true;
    KnownPosition = Location;
    MemoryUntil = GetWorld()->GetTimeSeconds() + 7;
}

void ASurvivorEnemy::OnDamageTaken(float, AActor* Causer)
{
    if (Causer) Hear(Causer->GetActorLocation());
    if (!bBoss || Health <= 0) return;

    const int32 NextPhase = Health <= 1250 ? 4 : Health <= 2500 ? 3 : Health <= 3750 ? 2 : 1;
    auto* Mode = GetWorld()->GetAuthGameMode<ASurvivorMode>();
    while (Phase < NextPhase)
    {
        ++Phase;
        FireTelegraph = 0;
        NextAttack = GetWorld()->GetTimeSeconds() + 1.8f;
        GetCharacterMovement()->MaxWalkSpeed = 245 + (Phase - 1) * 82;
        AttackDamage = 26 + (Phase - 1) * 5;
        ShotInterval = 2.45f - (Phase - 1) * .37f;
        if (Phase == 2) Armor = FMath::Max(Armor, 175.f);
        if (Mode) Mode->BossPhase(Phase);
    }
}

void ASurvivorEnemy::OnKilled()
{
    if (auto* AI = GetController<AAIController>()) AI->StopMovement();
    FireTelegraph = 0;
    DirectMove = FVector::ZeroVector;
    GetWorldTimerManager().ClearAllTimersForObject(this);
    if (auto* Mode = GetWorld()->GetAuthGameMode<ASurvivorMode>()) Mode->EnemyKilled(*this);
    SetLifeSpan(bBoss ? 8.f : 4.f);
}

void ASurvivorEnemy::MoveToward(FVector Destination)
{
    if (auto* AI = GetController<AAIController>())
        if (AI->MoveToLocation(Destination, 80.f) != EPathFollowingRequestResult::Failed)
        {
            DirectMove = FVector::ZeroVector;
            return;
        }

    const FVector Direction = (Destination - GetActorLocation()).GetSafeNormal2D();
    if (Direction.IsNearlyZero()) { DirectMove = Direction; return; }
    const FVector Origin = GetActorLocation();
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(EnemySteering), false, this);
    const float Turn = GetUniqueID() % 2 ? 1.f : -1.f;
    for (const float Offset : {0.f, Turn * 42.f, Turn * -42.f, Turn * 82.f, Turn * -82.f})
    {
        const FVector Candidate = Direction.RotateAngleAxis(Offset, FVector::UpVector);
        if (!GetWorld()->SweepTestByChannel(Origin, Origin + Candidate * 260, FQuat::Identity, ECC_WorldStatic,
            FCollisionShape::MakeSphere(39.f), Query))
        {
            DirectMove = Candidate;
            return;
        }
    }
    DirectMove = -Direction;
}

void ASurvivorEnemy::Tick(float Delta)
{
    Super::Tick(Delta);
    const auto* Mode = GetWorld()->GetAuthGameMode<ASurvivorMode>();
    if (Health > 0 && Mode && Mode->Screen == ESurvivorScreen::Playing && !DirectMove.IsNearlyZero())
        AddMovementInput(DirectMove);
}

bool ASurvivorEnemy::SeekReloadCover(const ASurvivorPlayer& Threat)
{
    auto* AI = GetController<AAIController>();
    auto* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
    if (!AI || !Nav) return false;

    const FVector Origin = GetActorLocation();
    const FVector Away = (Origin - Threat.GetActorLocation()).GetSafeNormal2D();
    const float Turn = GetUniqueID() % 2 ? 1.f : -1.f;
    const auto* Capsule = GetCapsuleComponent();
    const float Height = Capsule->GetScaledCapsuleHalfHeight();
    FCollisionQueryParams Query(SCENE_QUERY_STAT(ReloadCover), false, this);
    Query.AddIgnoredActor(&Threat);
    // Only sample when reloading with confirmed sight. Prefer nearby lateral cover.
    for (const float Radius : {320.f, 540.f})
    {
        for (const float Angle : {75.f, -75.f, 40.f, -40.f, 0.f})
        {
            const FVector Candidate = Origin + Away.RotateAngleAxis(Angle * Turn, FVector::UpVector) * Radius;
            FNavLocation Floor;
            if (!Nav->ProjectPointToNavigation(Candidate, Floor, FVector(80, 80, 170))) continue;
            const FVector Center = Floor.Location + FVector::UpVector * (Height + 2);
            if (GetWorld()->OverlapBlockingTestByChannel(Center, FQuat::Identity, ECC_Pawn,
                FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(), Height), Query)) continue;
            FHitResult Hit;
            if (!GetWorld()->LineTraceSingleByChannel(Hit, Threat.GetPawnViewLocation(),
                Center + FVector::UpVector * 48, ECC_Visibility, Query)) continue;
            if (!Hit.GetComponent() || Hit.GetComponent()->GetCollisionObjectType() != ECC_WorldStatic) continue;
            if (AI->MoveToLocation(Floor.Location, 35.f, false, true, false, true, nullptr, false)
                == EPathFollowingRequestResult::RequestSuccessful)
            {
                DirectMove = FVector::ZeroVector;
                return true;
            }
        }
    }
    return false;
}

void ASurvivorEnemy::Think()
{
    auto* Mode = GetWorld()->GetAuthGameMode<ASurvivorMode>();
    if (!Mode || Mode->Screen != ESurvivorScreen::Playing || Health <= 0) return;
    auto* Player = Mode->Player();
    if (!Player || Player->Health <= 0) return;

    const double Now = GetWorld()->GetTimeSeconds();
    const FVector Location = GetActorLocation();
    const FVector ToPlayer = Player->GetActorLocation() - Location;
    const float Distance = ToPlayer.Size();
    const FVector Eyes = Location + FVector(0, 0, bBoss ? 105 : 55);
    FHitResult Sight;
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(SurvivorSight), true, this);
    const bool bInSight = Distance < (bBoss ? 5100 : 3400) &&
        (Distance < 560 || FVector::DotProduct(ToPlayer.GetSafeNormal2D(), GetActorForwardVector()) > (bAlerted ? -.6f : .04f)) &&
        GetWorld()->LineTraceSingleByChannel(Sight, Eyes, Player->GetActorLocation(), ECC_Visibility, Query) &&
        Sight.GetActor() == Player;

    if (bInSight)
    {
        bAlerted = true;
        KnownPosition = Player->GetActorLocation();
        MemoryUntil = Now + 10;
    }
    else if (Now > MemoryUntil)
    {
        bAlerted = false;
    }

    if (Now < RecoveryUntil) return;
    if (Magazine == 0)
    {
        Magazine = Capacity;
        PlayAtPosition(ReloadCue, Location, .42f);
        RecoveryUntil = Now + (bBoss ? 2.15 : 1.5);
        if (!bBoss && bInSight && !SeekReloadCover(*Player))
        {
            const FVector Side = FVector::CrossProduct(FVector::UpVector, ToPlayer.GetSafeNormal2D());
            MoveToward(Location - ToPlayer.GetSafeNormal2D() * 330 + Side * (GetUniqueID() % 2 ? 480 : -480));
        }
        return;
    }

    if (bInSight && Distance < AttackDistance)
    {
        DirectMove = FVector::ZeroVector;
        if (auto* AI = GetController<AAIController>()) AI->StopMovement();
        SetActorRotation(FRotator(0, ToPlayer.Rotation().Yaw, 0));
        if (Now >= NextAttack)
        {
            if (bBoss && FireTelegraph == 0)
            {
                FireTelegraph = Now + (Phase == 4 ? .72 : 1.04);
                PlayAtPosition(WarningCue, Location, 1.15f);
                return;
            }
            if (Now < FireTelegraph) return;
            Shoot(*Player);
            --Magazine;
            FireTelegraph = 0;
            NextAttack = Now + ShotInterval * FMath::FRandRange(.86f, 1.18f);
        }
        else if (!bBoss && Archetype != 3 && Distance < 1250)
        {
            const FVector Side = FVector::CrossProduct(FVector::UpVector, ToPlayer.GetSafeNormal2D());
            MoveToward(Location + Side * (GetUniqueID() % 2 ? 350 : -350));
        }
        return;
    }

    FireTelegraph = 0;
    if (bAlerted)
    {
        if (FVector::DistSquared2D(Location, KnownPosition) > FMath::Square(160.f))
            MoveToward(KnownPosition);
        else
        {
            const FVector SearchOffset = FMath::VRand() * 420;
            KnownPosition += FVector(SearchOffset.X, SearchOffset.Y, 0);
        }
        return;
    }
    if (FVector::DistSquared2D(Location, PatrolPoint) < FMath::Square(150.f))
    {
        const FVector Offset = FMath::VRand() * 780;
        PatrolPoint = Anchor + FVector(Offset.X, Offset.Y, 0);
    }
    MoveToward(PatrolPoint);
}

void ASurvivorEnemy::Shoot(ASurvivorPlayer& Target)
{
    const FVector Origin = GetActorLocation() + FVector(0, 0, bBoss ? 105 : 48);
    PlayAtPosition(bBoss ? HeavyShotCue : ShotCue, Origin, .72f, bBoss ? .72f : .92f);
    FVector AimPoint = Target.GetActorLocation() + FVector(0, 0, 12);
    if (FMath::FRand() > Accuracy || (bBoss && Target.GetVelocity().SizeSquared2D() > FMath::Square(570.f)))
    {
        const FVector Side = FVector::CrossProduct(FVector::UpVector, (AimPoint - Origin).GetSafeNormal2D());
        AimPoint += Side * FMath::FRandRange(75.f, 185.f) * (FMath::RandBool() ? 1.f : -1.f);
    }
    FHitResult Impact;
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(SurvivorHostileShot), true, this);
    GetWorld()->LineTraceSingleByChannel(Impact, Origin, AimPoint, ECC_Visibility, Query);
    DrawDebugLine(GetWorld(), Origin, Impact.bBlockingHit ? Impact.ImpactPoint : AimPoint,
        bBoss ? FColor(244, 63, 28) : FColor(250, 117, 71), false, .075f, 0, bBoss ? 3.f : 1.1f);
    if (Impact.GetActor() == &Target)
        UGameplayStatics::ApplyDamage(&Target, AttackDamage, GetController(), this, nullptr);
}
