namespace Frontier.Campaign
{
using UnityEngine;
using A=TMPro.TextAlignmentOptions;
using S=OrbitGraphic.Style;

public sealed partial class SoloMenu
{
    bool tuningLook;

    void ControlOptions()
    {
        if(tuningLook)
        {
            TuneSticks();
            return;
        }
        bool automatic=LocalGameSettings.AutoAim;
        bool separate=LocalGameSettings.SeparateFire;
        bool swapped=controls && controls.JoysticksSwapped;
        void Pair(float y,string heading,string leftKey,string rightKey,string left,string right,
            bool leftOn,bool rightOn,System.Action<bool> choose)
        {
            Type(heading,-146,y,394,66,34,White);
            Press(leftKey,left,253,y,388,86,()=>{choose(false);Draw(4);},leftOn,false,29);
            Press(rightKey,right,662,y,388,86,()=>{choose(true);Draw(4);},rightOn,false,29);
        }

        Pair(214,T("Celowanie","Aiming"),"Aim.Auto","Aim.Manual",
            T("AUTOMATYCZNE","AUTOMATIC"),T("RĘCZNE","MANUAL"),
            automatic,!automatic,manual=>LocalGameSettings.SetAutoAim(!manual));
        Pair(115,T("Strzał ręczny","Manual fire"),"Trigger.Stick","Trigger.Button",
            T("DRĄŻEK","STICK"),T("PRZYCISK","BUTTON"),
            !automatic && !separate,!automatic && separate,LocalGameSettings.SetManualFire);
        string hint=automatic
            ? T("Skieruj widok na wroga. Broń wyrówna wysokość i otworzy ogień.",
                "Look toward an enemy to adjust elevation and fire automatically.")
            : separate
                ? T("Rozglądaj się drążkiem. Przytrzymaj OGIEŃ lub spację, aby strzelać.",
                    "Look around with the stick. Hold FIRE or Space to shoot.")
                : T("Przytrzymaj drążek celowania lub spację, aby strzelać.",
                    "Hold the aiming stick or Space to fire.");
        Type(hint,256,38,1204,49,28,Aqua,A.Center,false);
        Bar(256,4,1200,2,Trim);
        Pair(-57,T("Układ gałek","Stick layout"),"Stick.Down","Stick.Up",
            T("STANDARDOWY","STANDARD"),T("ZAMIENIONY","SWAPPED"),
            !swapped,swapped,value=>{if(controls)controls.SetJoystickLayout(value);});
        Press("Look.Tune",T("CZUŁOŚĆ I MARTWA STREFA","SENSITIVITY AND DEAD ZONE"),256,-156,1200,84,
            ()=>{tuningLook=true;Draw(4);},false,false,30);
        Mark(S.Forward,797,-156,49,49,Aqua);
        Type(T("Q / E   Obrót     •     Strzałki góra i dół   Widok     •     Home   Wycentruj",
               "Q / E   Turn     •     Up / down arrows   Look     •     Home   Center"),
            256,-217,1204,32,25,Pale,A.Center);
        Type(T("1–3   Moce     •     R   Broń     •     C   Kamera     •     Unik   1 s co 8 s",
               "1–3   Skills     •     R   Weapon     •     C   View     •     Dodge   1 s every 8 s"),
            256,-249,1204,32,25,Pale,A.Center);
    }

    void TuneSticks()
    {
        void Stepper(string key,string title,float y,int value,int step=10,int min=50,int max=150)
        {
            void Adjust(int change)
            {
                LocalGameSettings.Set(key,Mathf.Clamp(value+change,min,max));
                Draw(4);
            }
            Type(title,-40,y,605,66,32,White);
            Press(key+".Down","",385,y,121,84,()=>Adjust(-step)).interactable=value>min;
            Mark(S.Back,385,y,50,50,value>min?Pale:Trim);
            Type(value+"%",596,y,267,72,32,Aqua,A.Center);
            Press(key+".Up","",803,y,121,84,()=>Adjust(step)).interactable=value<max;
            Mark(S.Forward,803,y,50,50,value<max?Pale:Trim);
        }
        Stepper("LookX",T("Widok X • poziom","Look X • horizontal"),213,LocalGameSettings.LookX);
        Stepper("LookY",T("Widok Y • pion","Look Y • vertical"),115,LocalGameSettings.LookY);
        Stepper("LookZone",T("Martwa strefa celowania","Aim dead zone"),17,LocalGameSettings.LookZone,2,0,30);
        Stepper("MoveSensitivity",T("Czułość ruchu","Movement response"),-81,LocalGameSettings.MoveSensitivity);
        Type(T("TOP  •  W automacie broń dobiera wysokość. W trybie ręcznym puść drążek, by wyrównać lufę.",
               "TOP  •  Auto sets elevation. In manual mode release the stick to level the gun."),
            256,-294,1204,32,23,Pale,A.Center);
        Bar(256,-141,1200,2,Trim);
        Press("Look.Back",T("WRÓĆ","BACK"),-192,-205,298,86,()=>{tuningLook=false;Draw(4);},false,false,29);
        bool flip=LocalGameSettings.InvertLook;
        Press("Look.Invert",T("ODWRÓĆ Y","INVERT Y")+"   "+(flip?T("WŁ.","ON"):T("WYŁ.","OFF")),
            228,-205,506,86,()=>{LocalGameSettings.Set("InvertLook",flip?0:1);Draw(4);},flip,false,28);
        Press("Look.Defaults",T("DOMYŚLNE","DEFAULTS"),678,-205,362,86,
            ()=>{LocalGameSettings.ResetSticks();Draw(4);},false,false,28);
    }
}
}
