#include "SurvivorCampaign.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Kismet/GameplayStatics.h"

void ASurvivorHUD::DrawHUD()
{
    Super::DrawHUD();
    const auto* Mode = GetWorld()->GetAuthGameMode<ASurvivorMode>();
    if (!Canvas || !Mode || !Mode->Stats) return;
    const auto* Pawn = Mode->Player();
    const auto& Stats = *Mode->Stats;
    const float Scale = FMath::Min(Canvas->ClipX / 1280.f, Canvas->ClipY / 720.f);
    const float Left = (Canvas->ClipX - 1280 * Scale) * .5f;
    const float Top = (Canvas->ClipY - 720 * Scale) * .5f;
    const FLinearColor Ink(.018f,.028f,.038f,.93f);
    const FLinearColor Muted(.59f,.68f,.72f,1);
    const FLinearColor Pale(.91f,.95f,.96f,1);
    const FLinearColor Mint(.25f,.9f,.69f,1);
    const FLinearColor Gold(1,.66f,.29f,1);
    const FLinearColor Red(1,.22f,.15f,1);
    auto Panel = [&](float X, float Y, float W, float H, FLinearColor Color)
    {
        DrawRect(Color, Left + X * Scale, Top + Y * Scale, W * Scale, H * Scale);
    };
    auto Print = [&](const FString& Text, float X, float Y, FLinearColor Color, float Size = 1.f)
    {
        DrawText(Text, Color, Left + X * Scale, Top + Y * Scale, GEngine->GetMediumFont(), Size * Scale, false);
    };
    auto Meter = [&](float X, float Y, float Width, float Percent, FLinearColor Color)
    {
        Panel(X, Y, Width, 6, FLinearColor(.13f,.18f,.22f,1));
        Panel(X, Y, Width * FMath::Clamp(Percent, 0.f, 1.f), 6, Color);
    };
    if (Mode->Screen != ESurvivorScreen::Playing)
    {
        DrawRect(FLinearColor(.009f,.016f,.022f,.76f), 0, 0, Canvas->ClipX, Canvas->ClipY);
        Panel(190, 118, 900, 475, Ink);
        Panel(190, 118, 900, 4, Mint);
        FString Heading;
        TArray<FString> Rows;
        switch (Mode->Screen)
        {
        case ESurvivorScreen::Menu:
            Heading = TEXT("OPERATION: LAST SURVIVOR");
            Rows = {TEXT("[1]  Play Campaign"),
                UGameplayStatics::DoesSaveGameExist(TEXT("LastSurvivorCampaign"), 0) ?
                    TEXT("[2]  Continue Campaign") : TEXT("[2]  Continue Campaign  /  No checkpoint"),
                TEXT("[3]  Settings"), TEXT("[4]  Controls"), TEXT("[5]  Exit Game")};
            break;
        case ESurvivorScreen::Intro:
            Heading = Mode->RoundTitle().ToString();
            Rows = {FString::Printf(TEXT("ROUND %d     /     %d HOSTILES"), Mode->Round, Mode->Required),
                TEXT("Secure the sector. Resupply whenever you can."), TEXT("[ENTER]  Deploy")};
            break;
        case ESurvivorScreen::Paused:
            Heading = TEXT("OPERATION PAUSED");
            Rows = {TEXT("[ENTER]  Resume"), TEXT("[R]  Restart Round"), TEXT("[S]  Settings"), TEXT("[M]  Main Menu")};
            break;
        case ESurvivorScreen::Controls:
            Heading = TEXT("CONTROLS");
            Rows = {TEXT("WASD  Move     Mouse  Look     Shift  Sprint     Space  Jump"),
                TEXT("Left Mouse  Fire     Right Mouse  Aim     R  Reload"),
                TEXT("1 / 2 / 3  Weapons     C  Crouch     Z  Slow crouch"),
                TEXT("F  Interact     H  Heal     Tab  Inventory     Escape  Pause"),
                TEXT("[ESC]  Back")};
            break;
        case ESurvivorScreen::Settings:
        {
            Heading = TEXT("GRAPHICS");
            const TCHAR* Presets[] = {TEXT("Low"), TEXT("Medium"), TEXT("High"), TEXT("Epic")};
            for (int32 Index = 0; Index < 4; ++Index)
                Rows.Add(FString::Printf(TEXT("[%d]  %s%s"), Index + 1, Presets[Index],
                    Index == Mode->Graphics ? TEXT("  /  Selected") : TEXT("")));
            Rows.Add(TEXT("[ESC]  Back"));
            break;
        }
        case ESurvivorScreen::Inventory:
            Heading = TEXT("FIELD INVENTORY");
            if (Pawn)
            {
                Rows.Add(FString::Printf(TEXT("%s  /  %s  /  %s"), *Mode->Weapon(Pawn->Loadout[0]).Name.ToString(),
                    *Mode->Weapon(Pawn->Loadout[1]).Name.ToString(), *Mode->Weapon(Pawn->Loadout[2]).Name.ToString()));
                const TCHAR* Meds[] = {TEXT("Bandage"), TEXT("First Aid Kit"), TEXT("Medikit"), TEXT("Energy Drink")};
                for (int32 Index = 0; Index < 4; ++Index)
                    Rows.Add(FString::Printf(TEXT("[%d]  %-14s  x%d%s"), Index + 1, Meds[Index], Pawn->Medicine[Index],
                        Index == Pawn->SelectedMedicine ? TEXT("  /  Equipped") : TEXT("")));
            }
            Rows.Add(TEXT("[TAB]  Return to field     [H]  Use equipped supply in the field"));
            break;
        case ESurvivorScreen::Dead:
            Heading = TEXT("OPERATOR DOWN");
            Rows = {FString::Printf(TEXT("Round %d   /   %d of %d hostiles eliminated"), Mode->Round, Mode->Defeated, Mode->Required),
                TEXT("[ENTER]  Restart Round"), TEXT("[ESC]  Main Menu")};
            break;
        case ESurvivorScreen::Victory:
        {
            Heading = TEXT("TITAN OMEGA DEFEATED");
            const int32 Time = FMath::TruncToInt(Stats.Elapsed);
            const int32 Accuracy = Stats.Shots ? FMath::RoundToInt(100.f * Stats.Hits / Stats.Shots) : 0;
            const int32 Score = Stats.Eliminations * 100 + FMath::RoundToInt(Stats.DamageDealt * .24f) +
                FMath::Max(0, 1800 - FMath::RoundToInt(Stats.Elapsed));
            Rows = {FString::Printf(TEXT("3 / 3 rounds  |  %d eliminations  |  %d%% accuracy"), Stats.Eliminations, Accuracy),
                FString::Printf(TEXT("%0.f damage dealt  |  %0.f received  |  %d medical supplies used"),
                    Stats.DamageDealt, Stats.DamageReceived, Stats.Treatments),
                FString::Printf(TEXT("%02d:%02d elapsed  |  %d score  |  %d best"), Time / 60, Time % 60, Score, Stats.BestScore),
                TEXT("[ENTER]  Main Menu")};
            break;
        }
        default: break;
        }
        Print(Heading, 230, 167, Pale, 2.05f);
        for (int32 Index = 0; Index < Rows.Num(); ++Index)
            Print(Rows[Index], 235, 251 + Index * 45, Index == 0 ? Mint : Pale, 1.1f);
        return;
    }
    if (!Pawn) return;

    const float DamageFade = FMath::Clamp(1 - (GetWorld()->GetTimeSeconds() - Pawn->LastHit) * 3.4f, 0.f, 1.f);
    const float Warning = Pawn->Health < 27 ? .27f + .11f * FMath::Sin(7 * GetWorld()->GetTimeSeconds()) : 0;
    if (DamageFade + Warning > 0)
    {
        const FLinearColor Edge(.78f,.045f,.02f,FMath::Min(.73f, DamageFade * .43f + Warning));
        Panel(0,0,1280,9,Edge);
        Panel(0,711,1280,9,Edge);
        Panel(0,0,9,720,Edge);
        Panel(1271,0,9,720,Edge);
    }
    Panel(35, 32, 373, 68, Ink);
    Print(FString::Printf(TEXT("ROUND %02d  /  %s"), Mode->Round, *Mode->RoundTitle().ToString()), 48, 40, Mint, .82f);
    Print(Mode->Objective(), 48, 68, Pale, .92f);

    Panel(35, 580, 252, 106, Ink);
    Print(FString::Printf(TEXT("HEALTH  %03d"), FMath::CeilToInt(Pawn->Health)), 49, 591, Pale, .86f);
    Meter(49, 612, 224, Pawn->Health / Pawn->MaxHealth, Pawn->Health < 27 ? Red : Mint);
    Print(FString::Printf(TEXT("ARMOR  %03d"), FMath::CeilToInt(Pawn->Armor)), 49, 630, Muted, .75f);
    Print(TEXT("STAMINA"), 166, 630, Muted, .75f);
    Meter(49, 653, 105, Pawn->Armor / 100, FLinearColor(.26f,.59f,1));
    Meter(166, 653, 107, Pawn->Stamina / 100, Gold);

    Panel(990, 580, 255, 106, Ink);
    Print(Pawn->Weapon().Name.ToString(), 1005, 587, Mint, .94f);
    Print(FString::Printf(TEXT("%02d  /  %03d"), Pawn->Magazines[Pawn->Slot], Pawn->Reserve), 1005, 609, Pale, 1.8f);
    const TCHAR* Treatment[] = {TEXT("Bandage"), TEXT("First Aid"), TEXT("Medikit"), TEXT("Energy drink")};
    Print(FString::Printf(TEXT("[H]  %s  x%d"), Treatment[Pawn->SelectedMedicine], Pawn->Medicine[Pawn->SelectedMedicine]),
        1005, 650, Muted, .82f);

    const float Spread = (Pawn->bAim ? 6.f : 10.f) + FMath::Min(9.f, Pawn->GetVelocity().Size2D() / 55) +
        (Pawn->NextShot > GetWorld()->GetTimeSeconds() ? 5.f : 0);
    Panel(640 - Spread - 7, 359, 7, 2, Pale);
    Panel(640 + Spread, 359, 7, 2, Pale);
    Panel(639, 360 - Spread - 7, 2, 7, Pale);
    Panel(639, 360 + Spread, 2, 7, Pale);
    const FString Prompt = Mode->Prompt();
    if (!Prompt.IsEmpty()) Print(Prompt, 544, 427, Gold, 1.02f);
    if (Pawn->ReloadUntil > 0 || Pawn->HealUntil > 0)
    {
        const float Remaining = FMath::Max(Pawn->ReloadUntil, Pawn->HealUntil) - GetWorld()->GetTimeSeconds();
        Print(FString::Printf(TEXT("%s   %.1fs"), Pawn->ReloadUntil > 0 ? TEXT("Reloading") : TEXT("Applying treatment"),
            FMath::Max(0.f, Remaining)), 550, 469, Mint);
    }

    const int32 Heading = FMath::RoundToInt(FRotator::ClampAxis(Pawn->GetControlRotation().Yaw)) % 360;
    const TCHAR* Directions[] = {TEXT("N"), TEXT("NE"), TEXT("E"), TEXT("SE"), TEXT("S"), TEXT("SW"), TEXT("W"), TEXT("NW")};
    Panel(573, 31, 134, 33, Ink);
    Print(FString::Printf(TEXT("%s  %03d"), Directions[((Heading + 22) / 45) % 8], Heading), 606, 37, Pale, .93f);

    Panel(1090, 32, 155, 131, Ink);
    auto MapDot = [&](FVector Point, float Size, FLinearColor Color)
    {
        Panel(1167 + FMath::Clamp(Point.Y / 7000.f, -1., 1.) * 68 - Size / 2,
            95 - FMath::Clamp(Point.X / 7200.f, -1., 1.) * 54 - Size / 2, Size, Size, Color);
    };
    Print(TEXT("N"), 1162, 35, Muted, .68f);
    MapDot(Pawn->GetActorLocation(), 5, Pale);
    if (Mode->Defeated >= Mode->Required) MapDot(Mode->ExitPoint, 6, Mint);

    if (Mode->Boss && Mode->Boss->Health > 0)
    {
        const TCHAR* Phase[] = {TEXT("Armored Assault"), TEXT("Aggressive Pursuit"), TEXT("Reinforcements"), TEXT("Berserker Mode")};
        Panel(411, 111, 458, 64, Ink);
        Print(FString::Printf(TEXT("TITAN OMEGA  /  %s"), Phase[Mode->Boss->Phase - 1]), 425, 120, Gold, .96f);
        Meter(425, 151, 430, Mode->Boss->Health / Mode->Boss->MaxHealth, Red);
        if (Mode->Boss->FireTelegraph > 0) Print(TEXT("INCOMING ATTACK"), 542, 190, Red, 1.14f);
    }
}
