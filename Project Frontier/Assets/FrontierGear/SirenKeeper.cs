using UnityEngine;

public sealed partial class FoeRig
{
    sealed partial class Sculpt
    {
        // A public-address array repurposed as a weapon. Both bell drivers
        // pivot on their actual trunnions and the phase indicators spin.
        void SirenKeeper()
        {
            var magenta=C(0xFF2184,true);
            var night=C(0x2A2457);
            var enamel=C(0xF5C988);
            RPlate(0,P(0,.91f,0),P(1.46f,.424f,1.14f),night,rGraphite);
            RPlate(0,P(0,1.224f,-.21f),P(1.12f,.33f,.92f),rRubber,enamel);
            for(int s=-1;s<=1;s+=2)
            {
                RQuad(s,1,false);RQuad(s,-1,false);
                var pivot=P(.794f*s,1.424f,.04f);
                RLink(0,P(.43f*s,1.014f,-.284f),pivot,.204f,rSteel);
                RHinge(0,pivot,s,.208f,enamel);
                int horn=Joint(Motion.Gun,pivot,s);
                var lit=s<0?rBlue:magenta;
                Vector3 At(float d)=>pivot+Vector3.forward*d;
                void Ring(float a,float b,float lo,float hi,Color32 paint)
                    =>Tube(horn,At(a),At(b),lo,hi,paint,10);
                Ring(-.49f,.07f,.162f,.233f,rGraphite);
                Ring(-.37f,-.21f,.206f,.206f,lit);
                Ring(.04f,.561f,.218f,.419f,night);
                Ring(.52f,.59f,.433f,.433f,enamel);
                Ring(.591f,.639f,.411f,.41f,lit);
                Ring(.64f,.65f,.355f,.355f,rRubber);
                Ring(.651f,.73f,.21f,.111f,rSteel);
                RLens(horn,At(.734f),.087f,lit);
                var disc=At(.661f);
                int rotor=Joint(Motion.Drill,disc,s,0,horn);
                for(int i=0;i<5;i++){
                    var rot=Quaternion.Euler(0,0,i*72);
                    Box(rotor,disc+rot*P(0,.282f,0),P(.041f,.102f,.039f),lit,P(0,0,i*72));
                }
                Tube(0,P(s*.478f,1.06f,-.435f),P(s*.478f,2.088f,-.435f),.07f,.037f,rGraphite);
                Tube(0,P(s*.478f,1.86f,-.435f),P(s*.478f,2.129f,-.435f),.054f,.054f,lit);
            }
            int head=Joint(Motion.Head,P(0,1.46f,0));
            RPlate(head,P(0,1.69f,.04f),P(.698f,.62f,.647f),night,rSteel);
            Box(head,P(0,1.75f,.385f),P(.616f,.239f,.064f),rRubber);
            for(int i=-3;i<=3;i++)Box(head,P(i*.078f,1.746f,.424f),
                P(.044f,.058f+.047f*((i*i+2)%4),.042f),i==0?rLamp:magenta);
            RLens(0,P(0,.966f,.59f),.197f,rBlue);
        }
    }
}
