#include "SurvivorCampaign.h"

#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/Engine.h"
#include "GameFramework/GameUserSettings.h"
#include "InputKeyEventArgs.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
constexpr const TCHAR* SaveSlot = TEXT("LastSurvivorCampaign");
constexpr int32 Counts[] = {15, 25, 35};
const FName Maps[] = {
    TEXT("/Game/LastSurvivor/Maps/UrbanStrike"),
    TEXT("/Game/LastSurvivor/Maps/DarkForest"),
    TEXT("/Game/LastSurvivor/Maps/FinalStand")
};
const TCHAR* Titles[] = {TEXT("OPERATION URBAN STRIKE"), TEXT("OPERATION DARK FOREST"), TEXT("OPERATION FINAL STAND")};
const TCHAR* Supplies[] = {TEXT("ammunition"), TEXT("bandage"), TEXT("first aid kit"), TEXT("medikit"),
    TEXT("energy drink"), TEXT("armor"), TEXT("weapon")};
constexpr float LootReach = 242;
constexpr float ExitReach = 285;

int32 Score(const USurvivorCheckpoint& Stats)
{
    return Stats.Eliminations * 100 + FMath::RoundToInt(Stats.DamageDealt * .24f) +
        FMath::Max(0, 1800 - FMath::RoundToInt(Stats.Elapsed));
}
}

ASurvivorMode::ASurvivorMode()
{
    PrimaryActorTick.bCanEverTick = true;
    DefaultPawnClass = ASurvivorPlayer::StaticClass();
    PlayerControllerClass = ASurvivorController::StaticClass();
    HUDClass = ASurvivorHUD::StaticClass();
    static ConstructorHelpers::FObjectFinder<USoundBase> Victory(TEXT("/Game/LastSurvivor/Audio/S_Victory.S_Victory"));
    VictoryCue = Victory.Object;
}

void ASurvivorMode::BeginPlay()
{
    Super::BeginPlay();
    const FString Level = UGameplayStatics::GetCurrentLevelName(this);
    Round = Level == TEXT("FinalStand") ? 3 : (Level == TEXT("DarkForest") ? 2 : 1);
    Required = Counts[Round - 1];
    const auto* Settings = GEngine->GetGameUserSettings();
    if (Settings) Graphics = FMath::Clamp(Settings->GetOverallScalabilityLevel(), 0, 3);

    for (TActorIterator<AActor> It(GetWorld()); It; ++It)
    {
        const FVector Position = It->GetActorLocation();
        if (It->ActorHasTag(TEXT("LS.Encounter"))) EncounterLocations.Add(Position);
        if (It->ActorHasTag(TEXT("LS.Supply"))) SupplyLocations.Add(Position);
        if (It->ActorHasTag(TEXT("LS.Extraction"))) ExitPoint = Position;
        if (It->ActorHasTag(TEXT("LS.Boss"))) BossEntry = Position;
    }

    auto* Loaded = Cast<USurvivorCheckpoint>(UGameplayStatics::LoadGameFromSlot(SaveSlot, 0));
    const bool bResume = UGameplayStatics::HasOption(OptionsString, TEXT("Resume"));
    const bool bNew = UGameplayStatics::HasOption(OptionsString, TEXT("NewCampaign"));
    Stats = bResume && Loaded && Loaded->Round == Round && !Loaded->bComplete
        ? Loaded : NewObject<USurvivorCheckpoint>(this);
    if (Loaded) Stats->BestScore = Loaded->BestScore;
    Stats->Round = Round;
    if (Round == 1 && !bResume && !bNew) return;
    SetScreen(ESurvivorScreen::Intro);
    IntroUntil = GetWorld()->GetTimeSeconds() + 3.7f;
    if (bNew) UGameplayStatics::SaveGameToSlot(Stats, SaveSlot, 0);
}

void ASurvivorMode::StartRound()
{
    auto* Pawn = Player();
    if (!Pawn) return;
    Pawn->ApplyCheckpoint(*Stats);
    SetScreen(ESurvivorScreen::Playing);
    NextSpawn = GetWorld()->GetTimeSeconds() + 1.8f;
    for (int32 Index = 0; Index < SupplyLocations.Num(); ++Index)
    {
        const FVector Point = SupplyLocations[Index];
        AddPickup(Point, ESurvivorLoot::Ammo, Round == 3 ? 95 : 75);
        if (Index % Round == 0)
            AddPickup(Point + FVector(0, 68, 0), Index % 2 ? ESurvivorLoot::FirstAid : ESurvivorLoot::Medikit, 1);
        if (Index % 3 == 0)
            AddPickup(Point + FVector(68, 0, 0), ESurvivorLoot::Armor, 38);
        if (Index % 3 == 1)
            AddPickup(Point + FVector(-66, 0, 0), ESurvivorLoot::Bandage, 2);
        if (Index % 3 == 2)
            AddPickup(Point + FVector(0, -68, 0), ESurvivorLoot::Energy, 1);
        if (Index == 1 || Index == 4 || Index == 6)
            AddPickup(Point + FVector(-92, -78, 0), ESurvivorLoot::Weapon, Index == 1 ? 2 : Index == 4 ? 3 : 5);
    }
}

void ASurvivorMode::Tick(float Delta)
{
    Super::Tick(Delta);
    const float Now = GetWorld()->GetTimeSeconds();
    if (Screen == ESurvivorScreen::Intro && Now >= IntroUntil) StartRound();
    if (Screen != ESurvivorScreen::Playing || !Player()) return;
    Stats->Elapsed += Delta;
    Director();
    if (!Boss || Boss->Health <= 0 || Boss->Phase < 3) return;
    if (HazardUntil > 0 && Now >= HazardUntil)
    {
        if (FVector::DistSquared2D(Player()->GetActorLocation(), HazardPoint) < FMath::Square(240.f))
            UGameplayStatics::ApplyDamage(Player(), 24, Boss->GetController(), Boss, nullptr);
        HazardUntil = 0;
    }
    if (HazardUntil == 0 && Now >= NextHazard)
    {
        HazardPoint = Player()->GetActorLocation();
        HazardPoint.Z -= 84;
        HazardUntil = Now + 1.5f;
        NextHazard = Now + (Boss->Phase == 4 ? 4.2f : 6.0f);
        DrawDebugCircle(GetWorld(), HazardPoint, 240, 40, FColor::Orange, false, 1.5f, 0, 7,
            FVector::ForwardVector, FVector::RightVector, false);
    }
}

void ASurvivorMode::Director()
{
    if (Spawned >= Required || EncounterLocations.IsEmpty()) return;
    const float Now = GetWorld()->GetTimeSeconds();
    if (Now < NextSpawn) return;
    Enemies.RemoveAll([](const auto& Enemy) { return !Enemy.IsValid() || Enemy->Health <= 0; });
    if (Spawned >= WaveGoal)
    {
        if (!Enemies.IsEmpty()) return;
        ++Wave;
        WaveGoal = FMath::DivideAndRoundUp(Required * Wave, 3);
    }
    if (Enemies.Num() >= (Round + 3)) return;
    const auto* Pawn = Player();
    const auto* PC = GetWorld()->GetFirstPlayerController();
    FVector Eye = Pawn->GetActorLocation();
    FRotator View = Pawn->GetControlRotation();
    if (PC) PC->GetPlayerViewPoint(Eye, View);
    const FVector Position = Pawn->GetActorLocation();
    TArray<int32> Candidates;
    for (int32 Index = 0; Index < EncounterLocations.Num(); ++Index)
    {
        const FVector Point = EncounterLocations[Index];
        if (FVector::DistSquared2D(Point, Position) < FMath::Square(1050.f)) continue;
        const FVector EyeToPoint = Point - Eye;
        if (FVector::DotProduct(EyeToPoint.GetSafeNormal(), View.Vector()) > .53f)
        {
            FHitResult Hit;
            FCollisionQueryParams Query(SCENE_QUERY_STAT(EncounterSpawn), true, Pawn);
            if (!GetWorld()->LineTraceSingleByChannel(Hit, Eye, Point, ECC_Visibility, Query)) continue;
        }
        if (Enemies.ContainsByPredicate([&](const auto& Enemy)
            { return FVector::DistSquared2D(Enemy->GetActorLocation(), Point) < FMath::Square(440.f); })) continue;
        Candidates.Add(Index);
    }
    while (!Candidates.IsEmpty())
    {
        const int32 Candidate = FMath::RandRange(0, Candidates.Num() - 1);
        const FVector Point = EncounterLocations[Candidates[Candidate]];
        Candidates.RemoveAtSwap(Candidate);
        const int32 Type = FMath::RandRange(0, Round == 1 ? 1 : (Round == 2 ? 3 : 4));
        if (SpawnEnemy(Point, Type))
        {
            ++Spawned;
            NextSpawn = Now + FMath::FRandRange(.75f, 1.5f);
            return;
        }
    }
    NextSpawn = Now + .55f;
}

ASurvivorEnemy* ASurvivorMode::SpawnEnemy(FVector Position, int32 Type, bool bIsBoss, bool bExtra)
{
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding;
    auto* Enemy = GetWorld()->SpawnActor<ASurvivorEnemy>(Position, FRotator(0, FMath::FRandRange(-180.f, 180.f), 0), Params);
    if (!Enemy) return nullptr;
    Enemy->bBoss = bIsBoss;
    Enemy->bReinforcement = bExtra;
    Enemy->Configure(Type, Round, Position);
    Enemies.Add(Enemy);
    return Enemy;
}

void ASurvivorMode::AddPickup(FVector Position, ESurvivorLoot Type, int32 Quantity)
{
    auto* Actor = GetWorld()->SpawnActor<AStaticMeshActor>(Position, FRotator(0, 28, 0));
    if (!Actor) return;
    auto* Mesh = Actor->GetStaticMeshComponent();
    Mesh->SetMobility(EComponentMobility::Movable);
    Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetCanEverAffectNavigation(false);
    const TCHAR* Color = Type == ESurvivorLoot::Ammo ? TEXT("Paint") :
        Type == ESurvivorLoot::Weapon ? TEXT("Steel") :
        Type == ESurvivorLoot::Armor ? TEXT("Ice") : TEXT("Beacon");
    const FString Path = FString::Printf(TEXT("/Game/LastSurvivor/Materials/M_%s.M_%s"), Color, Color);
    if (auto* Material = LoadObject<UMaterialInterface>(nullptr, *Path)) Mesh->SetMaterial(0, Material);
    Actor->SetActorScale3D(Type == ESurvivorLoot::Weapon ? FVector(.58, .21, .16) : FVector(.38, .29, .24));
    Pickups.Add({Actor, Type, Quantity});
}

const FSurvivorPickup* ASurvivorMode::NearestPickup(FVector From) const
{
    const FSurvivorPickup* Best = nullptr;
    float BestDistance = FMath::Square(LootReach);
    for (const auto& Pickup : Pickups)
    {
        if (!Pickup.Actor.IsValid()) continue;
        const float Distance = FVector::DistSquared(From, Pickup.Actor->GetActorLocation());
        if (Distance >= BestDistance) continue;
        FHitResult Wall;
        if (GetWorld()->LineTraceSingleByChannel(Wall, From, Pickup.Actor->GetActorLocation(),
            ECC_Visibility, FCollisionQueryParams(SCENE_QUERY_STAT(LootVisibility), false, Player()))) continue;
        Best = &Pickup;
        BestDistance = Distance;
    }
    return Best;
}

void ASurvivorMode::Interact(ASurvivorPlayer& Pawn)
{
    if (Defeated >= Required && !bBossStarted &&
        FVector::DistSquared2D(Pawn.GetActorLocation(), ExitPoint) <= FMath::Square(ExitReach))
    {
        if (Round < 3) SaveNextRound();
        else if ((Boss = SpawnEnemy(BossEntry, 4, true)))
        {
            bBossStarted = true;
            Boss->Hear(Pawn.GetActorLocation());
            AddPickup(ExitPoint + FVector(-390, 330, -70), ESurvivorLoot::Ammo, 260);
            AddPickup(ExitPoint + FVector(-350, -330, -70), ESurvivorLoot::Medikit, 3);
            AddPickup(ExitPoint + FVector(380, -370, -70), ESurvivorLoot::Armor, 100);
        }
        return;
    }
    if (const auto* Pickup = NearestPickup(Pawn.GetActorLocation()))
        if (Pawn.AcceptLoot(Pickup->Kind, Pickup->Quantity))
        {
            Pickup->Actor->Destroy();
            Pickups.RemoveAll([](const auto& Item) { return !Item.Actor.IsValid() || Item.Actor->IsActorBeingDestroyed(); });
        }
}

void ASurvivorMode::EnemyKilled(const ASurvivorEnemy& Enemy)
{
    ++Stats->Eliminations;
    if (!Enemy.bBoss)
    {
        if (!Enemy.bReinforcement) ++Defeated;
        if (Defeated % 3 == 0 || Enemy.bReinforcement)
            AddPickup(Enemy.GetActorLocation() - FVector(0, 0, 65), ESurvivorLoot::Ammo, 28);
        return;
    }
    HazardUntil = 0;
    Stats->bComplete = true;
    Stats->BestScore = FMath::Max(Stats->BestScore, Score(*Stats));
    if (auto* Pawn = Player()) Pawn->WriteCheckpoint(*Stats);
    UGameplayStatics::SaveGameToSlot(Stats, SaveSlot, 0);
    if (VictoryCue) UGameplayStatics::PlaySound2D(this, VictoryCue);
    SetScreen(ESurvivorScreen::Victory);
}

void ASurvivorMode::BossPhase(int32 Phase)
{
    if (Phase != 3) return;
    NextHazard = GetWorld()->GetTimeSeconds() + 2;
    for (const float Side : {-1.f, 1.f})
    {
        const FVector Position = BossEntry + FVector(-1350, Side * 1180, -90);
        if (auto* Enemy = SpawnEnemy(Position, 4, false, true))
            if (auto* Pawn = Player()) Enemy->Hear(Pawn->GetActorLocation());
        AddPickup(ExitPoint + FVector(-610, Side * 420, -70), ESurvivorLoot::Ammo, 140);
        AddPickup(ExitPoint + FVector(-670, Side * 500, -70), ESurvivorLoot::Medikit, 1);
    }
}

void ASurvivorMode::Gunfire(FVector Origin)
{
    for (const auto& Enemy : Enemies) if (Enemy.IsValid()) Enemy->Hear(Origin);
}

void ASurvivorMode::PlayerKilled() { SetScreen(ESurvivorScreen::Dead); }

void ASurvivorMode::SaveNextRound()
{
    Player()->WriteCheckpoint(*Stats);
    Stats->Round = Round + 1;
    if (UGameplayStatics::SaveGameToSlot(Stats, SaveSlot, 0))
        Travel(Round + 1, TEXT("Resume"));
    else
        Stats->Round = Round;
}

void ASurvivorMode::Travel(int32 TargetRound, const FString& Options)
{
    UGameplayStatics::SetGamePaused(this, false);
    UGameplayStatics::OpenLevel(this, Maps[FMath::Clamp(TargetRound, 1, 3) - 1], true, Options);
}

void ASurvivorMode::SetScreen(ESurvivorScreen NewScreen)
{
    if (Screen == ESurvivorScreen::Playing && NewScreen != Screen)
        if (auto* Pawn = Player()) Pawn->ResetCombatInput();
    Screen = NewScreen;
    const bool bPaused = Screen == ESurvivorScreen::Paused || Screen == ESurvivorScreen::Inventory ||
        (Screen == ESurvivorScreen::Settings && SettingsReturn == ESurvivorScreen::Paused);
    UGameplayStatics::SetGamePaused(this, bPaused);
}

void ASurvivorMode::RouteKey(FKey Key)
{
    switch (Screen)
    {
    case ESurvivorScreen::Menu:
        if (Key == EKeys::Enter || Key == EKeys::One) Travel(1, TEXT("NewCampaign"));
        if (Key == EKeys::Two)
            if (const auto* Save = Cast<USurvivorCheckpoint>(UGameplayStatics::LoadGameFromSlot(SaveSlot, 0)))
                if (!Save->bComplete) Travel(Save->Round, TEXT("Resume"));
        if (Key == EKeys::Three) { SettingsReturn = Screen; SetScreen(ESurvivorScreen::Settings); }
        if (Key == EKeys::Four) SetScreen(ESurvivorScreen::Controls);
        if (Key == EKeys::Five) UKismetSystemLibrary::QuitGame(this, GetWorld()->GetFirstPlayerController(), EQuitPreference::Quit, false);
        break;
    case ESurvivorScreen::Intro:
        if (Key == EKeys::Enter) StartRound();
        break;
    case ESurvivorScreen::Playing:
        if (Key == EKeys::Escape) SetScreen(ESurvivorScreen::Paused);
        if (Key == EKeys::Tab) SetScreen(ESurvivorScreen::Inventory);
        break;
    case ESurvivorScreen::Inventory:
        if (Key == EKeys::Escape || Key == EKeys::Tab) SetScreen(ESurvivorScreen::Playing);
        if (auto* Pawn = Player(); Pawn && Pawn->HealUntil == 0)
        {
            if (Key == EKeys::One) Pawn->SelectedMedicine = 0;
            if (Key == EKeys::Two) Pawn->SelectedMedicine = 1;
            if (Key == EKeys::Three) Pawn->SelectedMedicine = 2;
            if (Key == EKeys::Four) Pawn->SelectedMedicine = 3;
        }
        break;
    case ESurvivorScreen::Paused:
        if (Key == EKeys::Escape || Key == EKeys::Enter) SetScreen(ESurvivorScreen::Playing);
        if (Key == EKeys::R) Travel(Round, TEXT("Resume"));
        if (Key == EKeys::M) Travel(1, TEXT(""));
        if (Key == EKeys::S) { SettingsReturn = Screen; SetScreen(ESurvivorScreen::Settings); }
        break;
    case ESurvivorScreen::Settings:
        if (Key == EKeys::Escape) { SetScreen(SettingsReturn); break; }
        if (Key == EKeys::One) Graphics = 0;
        else if (Key == EKeys::Two) Graphics = 1;
        else if (Key == EKeys::Three) Graphics = 2;
        else if (Key == EKeys::Four) Graphics = 3;
        else break;
        if (auto* Settings = GEngine->GetGameUserSettings())
        {
            Settings->SetOverallScalabilityLevel(Graphics);
            Settings->ApplySettings(false);
        }
        break;
    case ESurvivorScreen::Controls:
        if (Key == EKeys::Escape) SetScreen(ESurvivorScreen::Menu);
        break;
    case ESurvivorScreen::Dead:
        if (Key == EKeys::Enter || Key == EKeys::R) Travel(Round, TEXT("Resume"));
        if (Key == EKeys::Escape || Key == EKeys::M) Travel(1, TEXT(""));
        break;
    case ESurvivorScreen::Victory:
        if (Key == EKeys::Enter || Key == EKeys::Escape) Travel(1, TEXT(""));
        break;
    }
}

FText ASurvivorMode::RoundTitle() const { return FText::FromString(Titles[Round - 1]); }
ASurvivorPlayer* ASurvivorMode::Player() const { return Cast<ASurvivorPlayer>(UGameplayStatics::GetPlayerPawn(this, 0)); }

const FSurvivorWeapon& ASurvivorMode::Weapon(int32 Index) const
{
    const auto& Defaults = GetDefault<USurvivorArsenal>()->Weapons;
    Index = FMath::Clamp(Index, 0, Defaults.Num() - 1);
    return Arsenal && Arsenal->Weapons.IsValidIndex(Index) ? Arsenal->Weapons[Index] : Defaults[Index];
}

FString ASurvivorMode::Objective() const
{
    if (Defeated < Required)
        return FString::Printf(TEXT("Eliminate hostiles  %02d / %02d  |  Wave %d / 3"), Defeated, Required, FMath::Max(Wave, 1));
    if (bBossStarted) return TEXT("Defeat TITAN OMEGA");
    if (Round == 2) return TEXT("Outpost secured. Reach extraction.");
    return Round == 3 ? TEXT("Reach the fortress chamber") : TEXT("Reach the extraction zone");
}

FString ASurvivorMode::Prompt() const
{
    const auto* Pawn = Player();
    if (!Pawn) return FString();
    if (Defeated >= Required && !bBossStarted &&
        FVector::DistSquared2D(Pawn->GetActorLocation(), ExitPoint) <= FMath::Square(ExitReach))
        return Round == 3 ? TEXT("[F]  Start final battle") : TEXT("[F]  Extract");
    if (const auto* Pickup = NearestPickup(Pawn->GetActorLocation()))
        return Pickup->Kind == ESurvivorLoot::Weapon
            ? FString::Printf(TEXT("[F]  Equip %s"), *Weapon(Pickup->Quantity).Name.ToString())
            : FString::Printf(TEXT("[F]  Take %s  x%d"), Supplies[static_cast<int32>(Pickup->Kind)], Pickup->Quantity);
    return FString();
}

bool ASurvivorController::InputKey(const FInputKeyEventArgs& Params)
{
    if (Params.Event == IE_Pressed)
    {
        if (auto* Mode = GetWorld()->GetAuthGameMode<ASurvivorMode>())
        {
            const auto Before = Mode->Screen;
            Mode->RouteKey(Params.Key);
            if (Before != ESurvivorScreen::Playing || Before != Mode->Screen) return true;
        }
    }
    return Super::InputKey(Params);
}
