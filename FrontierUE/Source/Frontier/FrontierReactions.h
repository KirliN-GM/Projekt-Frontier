#pragma once
#include "FrontierStory.h"

namespace FrontierStory
{
    struct FSpoken
    {
        int32 Role, Cue;
        const TCHAR* PL;
        const TCHAR* EN;
    };
    struct FExchangeLine
    {
        int32 Completed;
        FVoice Call;
        FSpoken Reply;
    };

    // Short, localised transmissions from the mission contact. The spoken
    // replies are indexed by class and line in the existing PVA1 banks.
    inline constexpr FSpoken Path{1,4,TEXT("Droga wolna. Dalej!"),TEXT("Path's clear. Keep moving!")};
    inline constexpr FSpoken Static{3,4,TEXT("Sygnał wygasł."),TEXT("Signal lost.")};
    inline constexpr FSpoken Solved{3,5,TEXT("Jeden problem z głowy."),TEXT("One problem solved.")};
    inline constexpr FSpoken Airborne{3,1,TEXT("Dron wsparcia w powietrzu."),TEXT("Support drone airborne.")};
    inline constexpr FSpoken Wounded{2,10,TEXT("Osłaniam rannych."),TEXT("Covering the wounded.")};
    inline constexpr FSpoken Escort{2,11,TEXT("Trzymajcie się za mną!"),TEXT("Stay behind me!")};
    inline constexpr FSpoken ClearPath{4,5,TEXT("Tak kończą przeszkody."),TEXT("That's how I clear a path.")};
    inline constexpr FSpoken Suppress{4,11,TEXT("Ogień zaporowy!"),TEXT("Laying down fire!")};
    inline constexpr FSpoken Flank{0,7,TEXT("Przechodzę na flankę."),TEXT("Moving to the flank.")};
    inline constexpr FSpoken Pin{1,11,TEXT("Przygwożdżę ich!"),TEXT("I'll pin them down!")};
    inline constexpr FSpoken Move{0,6,TEXT("Zmieniam pozycję."),TEXT("Changing position.")};

    inline constexpr FExchangeLine Reports[]={
#define PF_MSG(N,Who,Pol,Eng,Clip) {N,{TEXT(Who),TEXT(Pol),TEXT(Eng)},Clip}
        PF_MSG(1,"ARES","W dzienniku jest jeszcze jeden lot. Za grodzią znajdziecie kopię.",
            "One more flight in the log. There's a copy past the bulkhead.",Path),
        PF_MSG(1,"ARES","Konwój do Kestrela. Wreszcie was słyszymy! A zagłuszacz?",
            "Convoy to Kestrel. We can finally hear you! What about the jammer?",Static),
        PF_MSG(1,"ARES","Prasa stanęła. Przez szyb widać dno zbiornika.",
            "The press has stopped. I can see the bottom of the tank.",ClearPath),
        PF_MSG(2,"Ira","Na dachu zapaliła się lampka. Słyszę Eden bez zakłóceń.",
            "The rooftop light just came on. Eden is coming through clearly.",Solved),
        PF_MSG(2,"Milo","Zawór otwarty. Muszę przeprowadzić dzieci obok filtra.",
            "Valve open. I need to get the children past the filter.",Escort),
        PF_MSG(3,"Kai","Silniki pracują! Trzymajcie ich z dala od rampy.",
            "Engines are running! Keep them away from the ramp.",Suppress),
        PF_MSG(3,"Nia","Chłodnia ruszyła. Te drony wciąż idą na sterownik!",
            "Coolant is flowing. The drones are still heading for the controller!",Pin),
        PF_MSG(3,"Teo","Mam na ekranie mały obiekt między wrakami. Wasz?",
            "Small contact between the wrecks. Is that yours?",Airborne),
        PF_MSG(7,"Ada","Przy wejściu czekają ludzie z surowicą. Mogą już wejść?",
            "The serum team is at the tunnel entrance. Can they go in?",Path),
        PF_MSG(7,"Sol","Matryca przestała dyktować nazwiska. Czy nadaje na zapasowym?",
            "The matrix stopped reading names. Is it still on the backup channel?",Static),
        PF_MSG(7,"Runa","Ludzie migają latarkami z okien. Widzą coś nad blokiem.",
            "People are flashing torches from their windows. Something's above the flats.",Airborne),
        PF_MSG(7,"Lena","Drzwi windy się otworzyły. Wywożę pierwsze dwa łóżka.",
            "The lift doors are open. I'm bringing out the first two beds.",Wounded),
        PF_MSG(5,"Igor","Linia stanęła. Ostatni dron spadł prosto do tygla.",
            "The line stopped. The last drone fell straight into the crucible.",ClearPath),
        PF_MSG(12,"Ewa","Na peronie cisza. Sprawdźcie, czy słychać syreny w tunelu.",
            "The platform is quiet. Can you still hear the sirens in the tunnel?",Static),
        PF_MSG(8,"Mira","Kapsuła osiem zaczyna się grzać. Gdzie są leki?",
            "Pod eight is warming up. Where's the medicine?",Airborne),
        PF_MSG(8,"Borys","Pierwszy kierowca widzi światło nad kabiną. To nasz zwiad?",
            "The lead driver sees a light over his cab. Is that our scout?",Airborne)
    };
    // During the second phase the active class calls for a different teammate.
    inline constexpr FExchangeLine Countercalls[]={
        PF_MSG(0,"","Zmienia rytm ataków. Przytrzymajcie go, obejdę z lewej.",
            "Attack pattern changed. Hold it here. I'll go left.",Pin),
        PF_MSG(0,"","Druga faza. Biorę środek. Kto wejdzie od boku?",
            "Second phase. I'll take the centre. Who can get around it?",Flank),
        PF_MSG(0,"","Znowu się rusza. Potrzebuję chwili, żeby opatrzyć ludzi.",
            "It's moving again. Give me a moment to dress these wounds.",Suppress),
        PF_MSG(0,"","Zmieniam częstotliwość. Zwiad, zejdź z osi ataku.",
            "Switching frequency. Scout, get out of the line of fire.",Move),
        PF_MSG(0,"","Teraz patrzy na mnie. Zabierzcie rannych za osłonę.",
            "It's looking at me now. Get the wounded into cover.",Wounded),
        PF_MSG(0,"","Pancerz puszcza. Podejdę bliżej, osłaniajcie mnie!",
            "The plating is giving way. Cover me while I move in!",Suppress)
#undef PF_MSG
    };
    static_assert(UE_ARRAY_COUNT(Reports)==UE_ARRAY_COUNT(Chapters));
    static_assert(UE_ARRAY_COUNT(Countercalls)==6);

    inline bool Extra(int32 Id){return Id>=FieldReport && Id<=PhaseResponse;}
    inline bool Reply(int32 Id){return Id==FieldResponse || Id==PhaseResponse;}
    inline const FExchangeLine& ExchangeFor(int32 Map,int32 Role,int32 Id)
    {
        return Id==PhaseReport || Id==PhaseResponse ? Countercalls[Role] : Reports[Map-1];
    }

    // A boss entrance and extraction are resolved first by UpdateRadio.
    // Finish the active radio transmission before starting a new exchange.
    inline int32 FollowUp(bool Arena,int32 Phase,bool ObjectiveDone,int32 Previous,int32 Heard)
    {
        if(Arena)
        {
            if(Previous==PhaseReport && !(Heard & (1<<PhaseResponse))) return PhaseResponse;
            if(Phase==2 && !(Heard & (1<<PhaseReport)))return PhaseReport;
        }
        else
        {
            if(Previous==FieldReport && !(Heard & (1<<FieldResponse)))return FieldResponse;
            if(ObjectiveDone && !(Heard & (1<<FieldReport)))return FieldReport;
        }
        return None;
    }
}
