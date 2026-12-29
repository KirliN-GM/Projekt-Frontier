// C12 â€˘ Only constructed by the isolated, Windows development, localhost
// campaign probe (FrontierNetProbe + FrontierMatchProbe + FrontierC12).
// Time runs on a monotonic clock. No artificial latency blocks the game thread.
// Replay traces contain movement, time and checksums, never keys or owner IDs.
struct FFrontierLineQuality
{
    static constexpr int32 Latencies[4]={0,60,120,200};
    static constexpr int32 Losses[3]={0,1,5};
    struct FLine
    {
        int32 Rtt=0,Loss=0,Jitter=0;
        FRandomStream Random;
        void Set(int32 Id,int32 Seed)
        {
            Rtt=Latencies[Id%4]; Loss=Losses[Id/4]; Jitter=Rtt?25:0;
            Random.Initialize(Seed);
        }
        // Packet loss in percent, jitter is a signed uniform deviation in ms
        // per direction. The first draw determines loss, the second the delay.
        double Delay(bool Cellular=false)
        {
            const int32 Draw=Random.RandRange(0,9999);
            const int32 Lag=Cellular?FMath::Max(120,Rtt):Rtt;
            const int32 Variation=FMath::Min(Cellular?FMath::Max(35,Jitter):Jitter,Lag/2);
            const int32 Offset=Random.RandRange(-Variation,Variation);
            return Draw<(Cellular?FMath::Max(1,Loss):Loss)*100?-1.:.001*(Lag*.5+Offset);
        }
    };
    struct FPending
    {
        TArray<uint8> Data;
        TSharedPtr<FInternetAddr> To;
        double Due=0.;
    };
    struct FSample
    {
        double When;
        FVector Position;
        uint32 Sequence,Checksum;
        bool Terminal;
    };
    struct FEcho { uint32 Serial=0; double When=0.; };

    FLine Line;
    TArray<FPending> Wire;
    TArray<FSample> Trace[3];
    uint32 Compared[3]={};
    FEcho Echo[128];
    TArray<double> Errors,Ages;
    uint32 LastAck=0;
    int32 Map,Party;
    int32 Offered=0,Lost=0,Interrupted=0,Peak=0,Tx=0,Rx=0,Stale=0,Problems=0;
    int32 Restored=0,Breaks=0,Returns=0,CellPort=-1,CellPackets=0,Quiet=0;
    int32 Checked=0,Wrong=0,Corrections=0,Discontinuities=0,Big=0;
    double Born,BlockedUntil=0,PauseAt=0,ReconnectAt=0,NextSample=0;
    uint64 InitialKiB=0,PeakKiB=0;
    bool Inject=true;
    int32 OutageMs=900,SuspendMs=1550;

    FFrontierLineQuality(int32 Level,int32 Size,int32 Pilot,double Now) : Map(Level),Party(Size),Born(Now)
    {
        const TCHAR* Args=FCommandLine::Get();
        int32 Offset=0;
        FParse::Value(Args,TEXT("C12Offset="),Offset);
        const int32 Id=(FrontierMissions::Ordinal(Map)-1+(Size-2)*7+FMath::Clamp(Offset,0,11))%12;
        Line.Set(Id,Map*3119+Size*101+(Pilot+1)*731+Id*17);
        if(FParse::Value(Args,TEXT("C12Rtt="),Line.Rtt)) Line.Jitter=Line.Rtt?25:0;
        FParse::Value(Args,TEXT("C12Loss="),Line.Loss);
        FParse::Value(Args,TEXT("C12Jitter="),Line.Jitter);
        Line.Rtt=FMath::Clamp(Line.Rtt,0,500);
        Line.Loss=FMath::Clamp(Line.Loss,0,25);
        Line.Jitter=FMath::Clamp(Line.Jitter,0,Line.Rtt/2);
        Inject=!FParse::Param(Args,TEXT("C12Steady"));
        FParse::Value(Args,TEXT("C12Outage="),OutageMs);
        FParse::Value(Args,TEXT("C12Suspend="),SuspendMs);
        OutageMs=FMath::Clamp(OutageMs,900,27000);
        SuspendMs=FMath::Clamp(SuspendMs,1550,27000);
        InitialKiB=PeakKiB=FPlatformMemory::GetStats().UsedPhysical/1024;
    }

    void Deliver(FSocket& Socket,const uint8* Data,int32 Size,const FInternetAddr& To)
    {
        int32 Sent=0;
        if(!Socket.SendTo(Data,Size,Sent,To) || Sent!=Size) ++Problems;
        else Tx+=Sent;
    }
    void Send(FSocket& Socket,const uint8* Data,int32 Size,const FInternetAddr& To,double Now)
    {
        ++Offered;
        const bool Mobile=Breaks==1 || To.GetPort()==CellPort;
        if(Mobile) ++CellPackets;
        const double Delay=Line.Delay(Mobile);
        if(Delay<0.) { ++Lost; return; }
        if(!Delay) { Deliver(Socket,Data,Size,To); return; }
        if(Wire.Num()>=256) { ++Problems; return; }
        FPending Packet;
        Packet.Due=Now+Delay;
        Packet.To=To.Clone();
        Packet.Data.Append(Data,Size);
        // Insert by due time, permitting real jitter inversions without
        // reversing equal-time packets at the next simulation tick.
        int32 Index=Wire.Num();
        while(Index && Packet.Due<Wire[Index-1].Due) --Index;
        Wire.Insert(MoveTemp(Packet),Index);
        Peak=FMath::Max(Peak,Wire.Num());
    }
    void Pump(FSocket& Socket,double Now)
    {
        if(Now>=NextSample)
        {
            NextSample=Now+.25;
            const uint64 Used=FPlatformMemory::GetStats().UsedPhysical/1024;
            PeakKiB=FMath::Max(PeakKiB,Used);
        }
        int32 Delivered=0;
        while(Delivered<Wire.Num() && Wire[Delivered].Due<=Now)
        {
            const auto& Packet=Wire[Delivered++];
            Deliver(Socket,Packet.Data.GetData(),Packet.Data.Num(),*Packet.To);
        }
        if(Delivered) Wire.RemoveAt(0,Delivered,EAllowShrinking::No);
    }
    bool Interrupt(double Now,int32 Stage,bool AtTerminal)
    {
        if(!Inject) return false;
        if(BlockedUntil>0) return Now<BlockedUntil;
        if(ReconnectAt || !AtTerminal || Breaks>=2 || Stage!=Breaks+1) return false;
        PauseAt=Now;
        BlockedUntil=Now+.001*(Breaks==0?OutageMs:SuspendMs);
        ++Breaks;
        Interrupted+=Wire.Num();
        Wire.Reset();
        return true;
    }
    void Reopen(double Now) { BlockedUntil=0; ReconnectAt=Now; }
    void Rebind(int32 Port,bool Idle)
    {
        ++Restored;
        if(Idle) ++Quiet;
        CellPort=Restored==1?Port:-1;
    }
    void Input(uint32 Serial,double Now) { Echo[Serial%128]={Serial,Now}; }
    void Accept(double Now,uint32 Ack)
    {
        if(ReconnectAt)
        {
            ++Returns;
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_C12 RESUME map=%d party=%d event=%d outage_ms=%d acquire_ms=%d total_ms=%d"),
                Map,Party,Breaks,FMath::RoundToInt32(1000.*(ReconnectAt-PauseAt)),FMath::RoundToInt32(1000.*(Now-ReconnectAt)),FMath::RoundToInt32(1000.*(Now-PauseAt)));
            if(Now-PauseAt>30.) ++Problems;
            ReconnectAt=0;
        }
        if(Ack<=LastAck) return;
        LastAck=Ack;
        const auto& Item=Echo[Ack%128];
        if(Item.Serial==Ack) Ages.Add((Now-Item.When)*1000.);
    }
    void Correct(double Delta,bool Continuous)
    {
        if(!Continuous) { ++Discontinuities; return; }
        if(!FMath::IsFinite(Delta)) { ++Problems; return; }
        if(Delta>1.) ++Corrections;
        if(Delta>100.) ++Big;
        Errors.Add(Delta);
    }
    void Publish(int32 Seat,uint32 Frame,double Now,FVector Location,bool End,uint32 CRC)
    {
        Trace[Seat].Add({Now-Born,Location,Frame,CRC,End});
    }
    void Compare(int32 Seat,uint32 Frame,uint32 CRC)
    {
        if(Frame<=Compared[Seat]) return;
        Compared[Seat]=Frame;
        const auto& Samples=Trace[Seat];
        for(int32 I=Samples.Num()-1;I>=0 && Samples[I].Sequence>=Frame;--I)
            if(Samples[I].Sequence==Frame)
            {
                ++Checked;
                if(Samples[I].Checksum!=CRC) ++Wrong;
                return;
            }
        ++Problems;
    }

    static double Percentile95(TArray<double>& Values)
    {
        if(Values.IsEmpty()) return 0.;
        Values.Sort();
        return Values[(95*Values.Num()-1)/100];
    }
    // Passive replay: run the recorded outbound snapshots through each
    // profile, in arrival order, retaining the newest sequence on reception.
    // It does not recompute player actions, AI or pickups. Missing terminal
    // states are retried at 100 ms until the 30 s grace window expires.
    struct FReplay
    {
        int32 Offered=0,Drops=0,Stale=0,Accepted=0,Retries=0,Reached=0;
        TArray<double> Age,Drift;
    };
    static bool Play(const TArray<FSample>& Samples,int32 Id,int32 Seed,FReplay& Stats)
    {
        if(Samples.Num()<2 || !Samples.Last().Terminal) return false;
        FLine Down;
        Down.Set(Id,Seed);
        struct FArrival { double Due; int32 Index; };
        TArray<FArrival> Arrivals;
        Arrivals.Reserve(Samples.Num());
        for(int32 I=0;I<Samples.Num();++I)
        {
            ++Stats.Offered;
            const double Delay=Down.Delay();
            if(Delay<0.) { ++Stats.Drops; continue; }
            Arrivals.Add({Samples[I].When+Delay,I});
        }
        Arrivals.Sort([](const FArrival& A,const FArrival& B) { return A.Due==B.Due?A.Index<B.Index:A.Due<B.Due; });
        int32 Source=0,Latest=-1;
        for(const auto& Delivery:Arrivals)
        {
            const auto& Packet=Samples[Delivery.Index];
            if(Latest>=0 && Samples[Latest].Sequence>=Packet.Sequence) { ++Stats.Stale; continue; }
            while(Source+1<Samples.Num() && Samples[Source+1].When<=Delivery.Due) ++Source;
            if(Source<Delivery.Index) return false;
            Latest=Delivery.Index;
            ++Stats.Accepted;
            Stats.Age.Add((Delivery.Due-Packet.When)*1000.);
            // Delay error at reception includes lift and respawn discontinuities.
            Stats.Drift.Add(FVector::Distance(Packet.Position,Samples[Source].Position));
        }
        for(int32 Retry=1;Retry<=295 && (Latest<0 || !Samples[Latest].Terminal);++Retry)
        {
            ++Stats.Offered; ++Stats.Retries;
            if(Down.Delay()<0.) { ++Stats.Drops; continue; }
            Latest=Samples.Num()-1;
            ++Stats.Accepted;
        }
        if(Latest<0 || !Samples[Latest].Terminal || Samples[Latest].Checksum!=Samples.Last().Checksum) return false;
        ++Stats.Reached;
        return true;
    }
    bool Replay() const
    {
        for(int32 Id=0;Id<12;++Id)
        {
            FReplay Stats;
            for(int32 I=0;I<Party;++I)
                if(!Play(Trace[I],Id,Map*100000+Party*10000+I*699+Id,Stats)) return false;
            if(Stats.Reached!=Party || Stats.Accepted+Stats.Stale+Stats.Drops!=Stats.Offered || Stats.Age.Num()<10) return false;
            const double Age95=Percentile95(Stats.Age),Drift95=Percentile95(Stats.Drift);
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_C12 REPLAY map=%d party=%d rtt=%d loss=%d jitter=%d offered=%d lost=%d stale=%d accepted=%d retried=%d age95_ms=%.2f drift95_cm=%.2f reached=%d"),
                Map,Party,Latencies[Id%4],Losses[Id/4],Id%4?25:0,Stats.Offered,Stats.Drops,Stats.Stale,Stats.Accepted,Stats.Retries,Age95,Drift95,Stats.Reached);
        }
        return true;
    }
    bool Report(int32 Seat,double Now)
    {
        if(Seat<0 && !Replay()) return false;
        const double Error95=Percentile95(Errors),Age95=Percentile95(Ages);
        const uint64 Used=FPlatformMemory::GetStats().UsedPhysical/1024;
        PeakKiB=FMath::Max(PeakKiB,Used);
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_C12 LIVE map=%d party=%d seat=%d rtt=%d loss=%d jitter=%d injected=%d elapsed_ms=%d offered=%d lost=%d flushed=%d queued=%d peak=%d stale=%d tx=%d rx=%d mobile=%d restored=%d quiet=%d returns=%d crc=%d wrong=%d normal=%d discontinuities=%d corrections=%d over100=%d e95_cm=%.2f max_cm=%.2f acks=%d ack95_ms=%.2f ram_kib=%llu rise_kib=%llu issues=%d"),
            Map,Party,Seat,Line.Rtt,Line.Loss,Line.Jitter,int32(Inject),FMath::RoundToInt32(1000.*(Now-Born)),Offered,Lost,Interrupted,Wire.Num(),Peak,Stale,Tx,Rx,CellPackets,Restored,Quiet,Returns,Checked,Wrong,
            Errors.Num(),Discontinuities,Corrections,Big,Error95,Errors.IsEmpty()?0.:Errors.Last(),Ages.Num(),Age95,static_cast<unsigned long long>(PeakKiB),static_cast<unsigned long long>(PeakKiB-InitialKiB),Problems);
        if(Problems || Wrong || !Tx || !Rx || !PeakKiB) return false;
        if(Seat<0) return Checked>=10*Party && (!Inject || (Restored==2 && Quiet==2 && CellPackets>0));
        return Ages.Num()>=10 && Errors.Num()>=10 && (!Inject || Seat!=1 || (Returns==2 && CellPackets>0));
    }
};

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierC12QualityTest,"Frontier.Data.C12Channels",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FFrontierC12QualityTest::RunTest(const FString&)
{
    using FQuality=FFrontierLineQuality;
    int32 Trials=0,Inversions=0,Retries=0;
    for(int32 Id=0;Id<12;++Id)
    {
        FQuality::FLine A,B;
        A.Set(Id,633); B.Set(Id,633);
        int32 Lost=0;
        bool InRange=true,Repeatable=true;
        for(int32 I=0;I<20000;++I)
        {
            const double T=A.Delay();
            Repeatable&=B.Delay()==T;
            if(T<0.) ++Lost;
            else InRange&=FMath::Abs(T*1000.-A.Rtt*.5)<=A.Jitter+.00001;
        }
        TestTrue(TEXT("Repeatable, bounded per-direction jitter"),Repeatable && InRange);
        TestTrue(TEXT("Loss rate within 0.6 percentage points"),A.Loss==0?Lost==0:FMath::Abs(Lost-A.Loss*200)<120);

        // Independent, synthetic 20 Hz movement and snapshot-loss fixtures.
        // Authored maps and real combat are checked in the process harness.
        for(int32 N=1;N<=FrontierMissions::Count;++N)
        for(int32 Size:{2,3})
        {
            const int32 Level=FrontierMissions::Id(N);
            FQuality::FReplay Stats;
            bool All=true;
            for(int32 Slot=0;Slot<Size;++Slot)
            {
                TArray<FQuality::FSample> Samples;
                const int32 End=80+Level;
                for(int32 Step=0;Step<=End;++Step)
                    Samples.Add({Step*.05,FVector(28.*Step,100.*Slot,0.),uint32(Step+1),uint32(1000+Step),Step==End});
                All&=FQuality::Play(Samples,Id,Level*100000+Size*10000+Slot*699+Id,Stats);
                Samples.Last().Terminal=false;
                All&=!FQuality::Play(Samples,Id,1,Stats);
            }
            TestTrue(TEXT("Every seat reaches final state, accounting for late and missing packets"),
                All && Stats.Reached==Size && Stats.Offered==Stats.Accepted+Stats.Stale+Stats.Drops);
            if(!A.Rtt) TestTrue(TEXT("No jitter for 0 ms profile"),!Stats.Stale && FQuality::Percentile95(Stats.Age)==0.);
            ++Trials; Inversions+=Stats.Stale; Retries+=Stats.Retries;
        }
    }
    // A trace with a deliberately inverted pair validates the stale filter.
    TArray<FQuality::FSample> Bunched;
    for(int32 I=0;I<100;++I)
        Bunched.Add({I*.002,FVector::ZeroVector,uint32(I+1),uint32(I),I==99});
    FQuality::FReplay Congested;
    TestTrue(TEXT("Late packets cannot roll back a newer state"),FQuality::Play(Bunched,3,200,Congested) && Congested.Stale>0);
    TestTrue(TEXT("Synthetic matrix includes terminal snapshot retries"),Trials==480 && Retries>0);
    FQuality Check(17,2,2,0.);
    Check.Inject=true; Check.OutageMs=900; Check.SuspendMs=1550;
    TestTrue(TEXT("Handover suspends only at first terminal"), !Check.Interrupt(1.,1,false) &&
        Check.Interrupt(1.,1,true) && Check.Interrupt(1.7,1,true) && !Check.Interrupt(2.,1,true));
    Check.Reopen(2.);
    Check.Accept(2.15,0);
    TestTrue(TEXT("Sleep is distinct, only once, and restores exactly once"), !Check.Interrupt(2.3,1,true) &&
        Check.Interrupt(3.,2,true) && Check.Interrupt(4.,2,true) && !Check.Interrupt(5.,2,true));
    Check.Reopen(5.);
    Check.Accept(5.2,0);
    Check.Accept(5.3,0);
    TestTrue(TEXT("Correct resumption count"),Check.Returns==2 && !Check.Problems && !Check.Interrupt(6.,3,true));
    FQuality Extended(21,3,3,0.);
    Extended.Inject=true; Extended.OutageMs=4500; Extended.SuspendMs=24000;
    TestTrue(TEXT("No premature return during a prolonged network switch"),Extended.Interrupt(1.,1,true) &&
        Extended.Interrupt(5.49,1,true) && !Extended.Interrupt(5.51,1,true));
    Extended.Reopen(5.51);
    Extended.Accept(5.81,0);
    TestTrue(TEXT("No premature resume of suspended session"),Extended.Interrupt(12.,2,true) &&
        Extended.Interrupt(35.99,2,true) && !Extended.Interrupt(36.01,2,true));
    Extended.Reopen(36.01);
    Extended.Accept(36.35,0);
    TestTrue(TEXT("Long interruptions retain a bounded queue and two distinct returns"),
        Extended.Returns==2 && !Extended.Problems && !Extended.Wire.Num());
    Check.Publish(0,8,2.,FVector::ZeroVector,false,77);
    Check.Publish(0,9,3.,FVector::ZeroVector,false,78);
    Check.Compare(0,8,77); Check.Compare(0,8,77); Check.Compare(0,9,79);
    TestTrue(TEXT("Distinct echoed snapshots detect one deliberate divergence"),Check.Checked==2 && Check.Wrong==1);
    UE_LOG(LogTemp,Display,TEXT("FRONTIER_C12 SYNTHETIC trials=%d late=%d retries=%d"),Trials,Inversions+Congested.Stale,Retries);
    return true;
}
#endif
