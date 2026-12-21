using UnityEngine;

public sealed partial class FoeRig
{
    sealed partial class Sculpt
    {
        void Commandant()
        {
            var red=C(0xBE2724);
            var black=C(0x232934);
            RPlate(0,P(0,.91f,0),P(1.02f,.38f,.76f),rGraphite,rSteel);
            RPlate(0,P(0,1.3f,-.04f),P(1.34f,.59f,.86f),black,red);
            RPlate(0,P(0,1.34f,.4f),P(.96f,.39f,.16f),red,rMaroon);
            RLens(0,P(0,1.35f,.48f),.14f,rBlue);
            for(int s=-1;s<=1;s+=2)
            {
                RBiped(s,P(.31f*s,.91f,0),P(.43f*s,.55f,.19f),P(.51f*s,.16f,-.08f),.158f,red,false);
                var pivot=P(.83f*s,1.38f,0);
                RLink(0,P(.46f*s,1.33f,-.14f),pivot,.194f,rSteel);
                RHinge(0,pivot,s,.204f,rMaroon);
                RPlate(0,P(.49f*s,1.52f,-.48f),P(.36f,.81f,.42f),rGraphite,red);
                for(int i=0;i<2;i++)
                    RLens(0,P(.49f*s,1.69f+i*.155f,-.26f),.069f,rLamp);
            }
            int head=Joint(Motion.Head,P(0,1.56f,0));
            RPlate(head,P(0,1.8f,.08f),P(.615f,.428f,.543f),black,red);
            Box(head,P(0,1.86f,.36f),P(.63f,.16f,.093f),rRubber);
            Box(head,P(0,1.85f,.413f),P(.52f,.062f,.034f),rBlue);
            RStripe(head,P(0,2.053f,.206f),4,.103f);

            // The drum rotates about its own bore and follows the gun's recoil.
            var mount=P(.86f,1.38f,0);
            int gun=Joint(Motion.Gun,mount);
            RPlate(gun,mount,P(.525f,.52f,.81f),rGraphite,red);
            int drum=Joint(Motion.Drill,mount,1,0,gun);
            for(int i=0;i<6;i++)
            {
                var bore=mount+Quaternion.Euler(0,0,i*60)*P(0,.151f,0);
                Tube(drum,bore+P(0,0,.37f),bore+P(0,0,1.19f),.072f,.071f,rNickel,6);
                Tube(drum,bore+P(0,0,1.18f),bore+P(0,0,1.212f),.056f,.049f,rRed,6);
            }
            Tube(drum,mount+P(0,0,.84f),mount+P(0,0,1.07f),.235f,.228f,black);
            Tube(drum,mount+P(0,0,.99f),mount+P(0,0,1.05f),.239f,.237f,red);

            var shoulder=P(-.83f,1.38f,0);
            int arm=Joint(Motion.Arm,shoulder,-1);
            var shield=P(-.85f,1.14f,.67f);
            RLink(arm,shoulder,shield,.18f,rSteel);
            RPlate(arm,shield,P(.87f,1.32f,.187f),black,red);
            for(int s=-1;s<=1;s+=2)
            {
                Box(arm,shield+P(.357f*s,0,.097f),P(.128f,1.33f,.081f),red);
                Box(arm,shield+P(.358f*s,.237f,.144f),P(.049f,.351f,.021f),rBlue);
                for(int i=0;i<3;i++)
                    Box(arm,shield+P(.119f*s,.019f-i*.16f,.11f),P(.279f,.065f,.052f),rNickel,P(0,0,-28*s));
            }
        }
    }
}
