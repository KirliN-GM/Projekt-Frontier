#include "FrontierGame.h"
#include "FrontierCareer.h"
#include "FrontierEncounterRules.h"
#include "FrontierMenuSave.h"
#include "GameFramework/CharacterMovementComponent.h"

void AFrontierPilot::Spot(int32 Id)
{
    if (CanRecordCareer()) Career->Observe(Id);
}

void AFrontierPilot::NoteKill(int32 Species)
{
    if (CanRecordCareer() && Species>=0 && Species<26) Career->Observe(Species,true);
    if (Species>=0 && Species<26 && FrontierEncounters::Species[Species].Rank<3) Defeated.Add(Species);
}

void AFrontierPilot::SettleMission(int32 Kills,bool bSide)
{
    if (bCleared || Life<=0) return;
    bCleared=true;
    Pads.Clear();
    GetCharacterMovement()->StopMovementImmediately();
    GetCharacterMovement()->DisableMovement();
    bChest=CanRecordCareer() && FMath::RandRange(0,99)<Campaign.ChestPercent;
    if (CanRecordCareer())
    {
        const auto& Map=Campaign.Maps[MapId-1];
        int32 Budget=Field.Weight, Earned=0;
        if (bShip)
        {
            Budget=0;
            for (const auto& Post:FrontierRangeRules::Posts)
                Budget+=FrontierEncounters::Species[Post.Id].XP;
        }
        for (int32 Id:Defeated) Earned+=FrontierEncounters::Species[Id].XP;
        if (Kills>Defeated.Num()) Earned+=(Kills-Defeated.Num())*5;
        const int32 XP=Map.MainXP+Map.BossXP+(bSide?Map.SideXP:0)+
            FrontierEncounters::XP(Map.KillXP-Map.BossXP,Budget,Earned);
        const int32 Credits=Career->GetCredits(),Premium=Career->GetPremium();
        const int32 Count=Career->GetItems().Num();
        const TArray<int32> Materials=Career->GetMaterials();
        if (Career->RecordEvacuation(RoleIndex,bChest,XP,Map.MainCredits+(bSide?Map.SideCredits:0),MapId,&Defeated,WorldFx.Supplies()))
        {
            SumXP=XP;
            SumCredits=Career->GetCredits()-Credits;
            SumPremium=Career->GetPremium()-Premium;
            for (int32 I=0;I<Materials.Num();++I) SumMats+=Career->GetMaterials()[I]-Materials[I];
            OutcomeFirst=Count;
        }
        else { bCareerWriteError=true; bChest=false; }
    }
    PlayCue(bChest?TEXT("open_box"):TEXT("Cleared"));
}
