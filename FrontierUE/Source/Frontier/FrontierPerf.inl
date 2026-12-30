// Development-only render stress sequence. The production campaign logic
// is still running. Extra actors here are visual, with no combat authority.
if(Shared->bShip || !Career || Career->SlotBase!=TEXT("FrontierCareer_FrontierVerify") ||
    !FParse::Param(FCommandLine::Get(),TEXT("FrontierFlightTest")) || !HasMissionView())
{
    UE_LOG(LogTemp,Error,TEXT("FRONTIER_B8 invalid isolated fixture"));
    FPlatformMisc::RequestExit(false);
    return;
}
constexpr int32 Count=24;
if(PerfCrowd.IsEmpty())
{
    PerfCrowd.SetNum(Count+1);
    UE_LOG(LogTemp,Display,TEXT("FRONTIER_B8 begin map=%d count=%d baseline=%d"),
        Shared->MapId,Count,int32(FParse::Param(FCommandLine::Get(),TEXT("FrontierPerfBaseline"))));
}
const float Dt=GetWorld()->GetDeltaSeconds();
const float T=PerfTime;
PerfTime+=Dt;
const int32 Phase=T<4?2:T<8?3:T<11?4:5;
const bool NearBoss=Phase==5;
const FVector Origin=Feet();
const float FloorZ=float(Origin.Z);
float SaveMs=0;
int32 HitCount=0,Used=0;
// Keep the camera and crowd local to the same landing area across runs.
if(!NearBoss)
{
    for(int32 I=0;I<Count;++I)
    {
        auto& Puppet=PerfCrowd[I];
        if(Phase==4 && I%2==0){Puppet.Hide(T,true);continue;}
        const float Shift=I*.79f+2.6f*T;
        const FVector At=Origin+FVector((I/6-1.5)*216.+51.*FMath::Sin(Shift),
                                      (I%6-2.5)*237.+42.*FMath::Cos(Shift),0);
        const FVector Ray=(At-Origin).GetSafeNormal2D();
        const bool Hit=Phase==3 && FMath::FloorToInt(T*4)!=FMath::FloorToInt(PerfTime*4) && I%3!=1;
        if(Hit)
        {
            Puppet.Recoil(Ray,65.f,true,false,T);
            Shared->WorldFx.Contact(*this,At+FVector(0,0,85),Ray,FloorZ,85,20,false,false);
            ++HitCount;
        }
        if(!Puppet.Draw(*this,I,At,float((-Ray).Rotation().Yaw),T,157.f,0,0,Hit?1.f:0.f,
            FrontierTactics::UpdateInterval(FVector::DistSquared2D(At,Origin),false,false,Hit)))
            UE_LOG(LogTemp,Error,TEXT("FRONTIER_B8 missing model %d"),I);
    }
}
if(Phase==3 && PerfKits<4 && T>=4.5f+PerfKits)
{
    // Measure a real synchronous inventory commit under -UserDir. Do not
    // grant stock, heal or save anything in a production account.
    Career->SmallLeft=4-PerfKits;
    float Health=25.f;
    const double Start=FPlatformTime::Seconds();
    const bool Saved=Career->UseKit(0,Health,100.f);
    SaveMs=float((FPlatformTime::Seconds()-Start)*1000.);
    ++PerfKits;
    if(!Saved || Health!=75.f || Career->Kits(0)!=4-PerfKits)
    { UE_LOG(LogTemp,Error,TEXT("FRONTIER_B8 kit write failed")); }
    else Used=1;
}
if(NearBoss)
{
    for(int32 I=0;I<Count;++I) PerfCrowd[I].Hide(T,false);
    Preferences->ViewMode=2;
    SetActorRotation(FRotator::ZeroRotator);
    const FVector At=Origin+FVector(540.+65.*FMath::Sin(T*2.f),40.*FMath::Cos(T*2.f),0.);
    const float Warn=FMath::Fmod(T,1.5f);
    if(!PerfCrowd[Count].Draw(*this,FrontierMissions::BossPage(Shared->MapId),At,180,T,355.f,
        Warn<.48f?Warn/.48f:0.f,Warn>=.48f&&Warn<.65f?1.f:0.f,0.f,0.f))
        UE_LOG(LogTemp,Error,TEXT("FRONTIER_B8 missing leader"));
    const int32 FullTris=PerfCrowd[Count].CloseTriangles();
    if(FullTris>=120000) BossVisibleTime+=Dt;
    if(T<15.f && PerfTime>=15.f)
    {
        const auto* Readback=UFrontierCareer::Read();
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_BOSS tris=%d visible=%.3f"),FullTris,BossVisibleTime);
        if(BossVisibleTime<1.f || PerfKits!=4 || !Readback || Readback->Kits(0)!=0 || Readback->CurrentRevision()!=Career->CurrentRevision())
        { UE_LOG(LogTemp,Error,TEXT("FRONTIER_B8 detail or kit verification failed")); }
        else { UE_LOG(LogTemp,Display,TEXT("FRONTIER_B8 PASS kits=%d"),PerfKits); }
    }
}
const auto Stat=FrontierCreatureMetrics::Collect();
#define FRONTIER_B8_VALUE(Key,Value) CSV_CUSTOM_STAT(FrontierB8,Key,Value,ECsvCustomStatOp::Set)
FRONTIER_B8_VALUE(Phase,Phase);
FRONTIER_B8_VALUE(SceneMs,int32(T*1000));
FRONTIER_B8_VALUE(SaveMs,SaveMs);
FRONTIER_B8_VALUE(Used,Used);
FRONTIER_B8_VALUE(Hits,HitCount);
FRONTIER_B8_VALUE(SkinMs,float(Stat.SkinMs));
FRONTIER_B8_VALUE(DecodeMs,float(Stat.DecodeMs));
FRONTIER_B8_VALUE(UploadKiB,float(Stat.UploadBytes/1024.));
FRONTIER_B8_VALUE(DecodedMiB,float(Stat.SkinBytes/1048576.));
FRONTIER_B8_VALUE(Skinned,Stat.Skinned);
FRONTIER_B8_VALUE(Drawn,Stat.Draws);
FRONTIER_B8_VALUE(Detail,Stat.VisibleDetail);
FRONTIER_B8_VALUE(DeathSkins,Stat.DeathSkins);
FRONTIER_B8_VALUE(Created,Stat.Created);
FRONTIER_B8_VALUE(Skipped,Stat.Skipped);
FRONTIER_B8_VALUE(Tris,Stat.Triangles);
#undef FRONTIER_B8_VALUE
