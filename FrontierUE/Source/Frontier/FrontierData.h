#pragma once

#include "CoreMinimal.h"

struct FFrontierMap
{
    int32 Id = 0;
    FString Name;
    FString NameEN;
    FString Description;
    FString DescriptionEN;
    int32 BossId = 0, BossXP = 0, KillXP = 0;
    FString Boss;
    FString BossEN;
    bool bIndoor = false;
    FString Mission;
    FString MissionEN;
    FString Side;
    FString SideEN;
    FString Request,RequestEN;
    int32 MainXP = 0, MainCredits = 0;
    int32 SideXP = 0, SideCredits = 0;
    float HP = 0.f;
    float Armor = 0.f;
    TArray<FString> Sectors, SectorsEN;
    TArray<FString> ObjectivesPL, ObjectivesEN, MoveNames, MoveNamesEN;
};

struct FFrontierClass
{
    int32 Id = 0;
    FString Name;
    FString NameEN;
    FString Weapon;
    FString Ability;
    FString AbilityEN;
    float Duration = 0, Cooldown = 0;
    FVector Muzzle = FVector::ZeroVector; // cm, relative to the soles
    float HP = 0.f;
    float Speed = 0.f; // Metres per second, before abilities.
    float Armor = 0.f; // Percentage damage reduction.
    float Hit = 0.f;
    float Rate = 0.f; // Shots per second.
    float Range = 0.f; // Metres.
    float Reload = 0.f; // Seconds.
    int32 Capacity = 0;
    int32 TalentMask = 0; // Snapshot of the approved loadout, never a fire command field.
};

struct FFrontierBox
{
    FTransform Transform = FTransform::Identity;
    FColor Color = FColor::White;
    FName Kind = NAME_None;
    bool bSolid = false;
    bool bCylinder = false;
};

struct FFrontierJob
{
    FVector Point = FVector::ZeroVector;
    FString Label;
    float Hold = 0.f;
};

struct FFrontierData
{
    // A failed reload keeps the last complete snapshot intact.
    bool Load(FString& OutError);

    TArray<FFrontierMap> Maps;
    TArray<FFrontierClass> Classes;
    TArray<FFrontierBox> Boxes;
    TArray<FFrontierJob> Jobs;
    FVector Spawn = FVector::ZeroVector;
    FVector Terminal = FVector::ZeroVector;
    FVector Key = FVector::ZeroVector;
    FVector Boss = FVector::ZeroVector;
    FVector Gate = FVector::ZeroVector;
    FVector Exit = FVector::ZeroVector;
    int32 ChestPercent = 0;
};
