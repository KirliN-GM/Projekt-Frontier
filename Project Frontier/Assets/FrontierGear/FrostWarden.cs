using UnityEngine;

public sealed partial class FoeRig
{
    sealed partial class Sculpt
    {
        // A pair of cryogenic lances fed by fans of articulated cooling vanes.
        void FrostWarden()
        {
            var frost=C(0xD6EDFA);
            var navy=C(0x193454);
            var blue=C(0x19DBFF,true);
            RPlate(0,P(0,.91f,0),P(1.02f,.37f,.71f),navy,rSteel);
            RPlate(0,P(0,1.31f,-.04f),P(1.31f,.57f,.86f),navy,frost);
            RLens(0,P(0,1.28f,.42f),.185f,blue);
            for(int s=-1;s<=1;s+=2)
            {
                RBiped(s,P(.31f*s,.91f,0),P(.429f*s,.548f,.19f),P(.503f*s,.157f,-.08f),.155f,frost,false);
                var pivot=P(.83f*s,1.375f,.016f);
                RLink(0,P(.46f*s,1.33f,-.15f),pivot,.194f,rSteel);
                RHinge(0,pivot,s,.204f,navy);
                int gun=Joint(Motion.Gun,pivot,s);
                RPlate(gun,pivot,P(.432f,.45f,.942f),navy,frost);
                Tube(gun,pivot+P(0,0,.4f),pivot+P(0,0,.934f),.172f,.03f,blue,6);
                for(int i=-1;i<=1;i++)
                {
                    var q=Quaternion.Euler(0,0,120*i);
                    Tube(gun,pivot+q*P(0,.197f,.31f),pivot+q*P(0,.126f,.83f),.09f,.015f,rSteel,5);
                }
                var socket=P(.395f*s,1.443f,-.316f);
                int fin=Joint(Motion.Fin,socket,-s);
                for(int i=0;i<3;i++)
                {
                    var tip=socket+P((.084f+i*.29f)*s,.98f-i*.145f,-.171f);
                    Tube(fin,socket,tip,.151f,.018f,i==1?blue:frost,5);
                    Tube(fin,socket,Vector3.Lerp(socket,tip,.45f),.182f,.11f,navy,5);
                }
            }
            int head=Joint(Motion.Head,P(0,1.556f,0));
            RPlate(head,P(0,1.79f,.092f),P(.616f,.474f,.568f),navy,frost);
            Box(head,P(0,1.785f,.383f),P(.587f,.182f,.076f),rRubber);
            for(int s=-1;s<=1;s+=2)
                Box(head,P(.124f*s,1.78f,.431f),P(.208f,.054f,.028f),blue,P(0,0,16*s));
        }
    }
}
