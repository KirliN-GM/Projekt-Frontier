namespace Frontier.Campaign
{
using UnityEngine;

internal sealed partial class ScoutGear
{
    // All four shoulder weapons share the same wrist and support sockets.
    // The removable magazine is mounted separately in ScoutFeed.
    static float Muzzle(FrontierRole role)=>role switch
    {
        FrontierRole.Scout=>.76f,
        FrontierRole.Technician=>.56f,
        FrontierRole.Assault=>.53f,
        _=>.36f
    };

    static void Barrel(Builder b,FrontierRole role)
    {
        float tip=Muzzle(role);
        void Tube(float from,float to,float radius,Color32 tint,float y=.107f,float x=0)
        {
            b.Loft(tint,new Ring(x,y,from,radius,radius),new Ring(x,y,to,radius,radius));
        }
        Tube(.18f,.34f,.038f,Gunmetal);
        if(role==FrontierRole.Scout)
        {
            Tube(.33f,.65f,.019f,Graphite);
            Tube(.336f,.395f,.033f,Alloy);
            for(int i=0;i<5;i++)Tube(.4f+.025f*i,.413f+.025f*i,.022f,Gunmetal);
            Tube(.597f,tip,.031f,Graphite);
            Tube(.606f,.622f,.033f,Gold);
            Tube(.707f,.735f,.033f,Gunmetal);
            // Low sight, with dark rubber eye guard and coated blue objective.
            for(int i=0;i<2;i++)b.Plate(0,.177f,-.016f+i*.108f,.026f,.045f,.032f,.005f,Graphite);
            Tube(-.097f,.17f,.024f,Gunmetal,.204f);
            Tube(-.117f,-.066f,.034f,Graphite,.204f);
            Tube(-.118f,-.117f,.024f,Charge,.204f);
            Tube(.117f,.19f,.037f,Graphite,.204f);
            Tube(.155f,.164f,.039f,Gold,.204f);
            Tube(.189f,.192f,.028f,Glow,.204f);
        }
        else if(role==FrontierRole.Technician)
        {
            // Reinforced heat shield and twin side capacitors.
            Tube(.319f,tip,.064f,Gunmetal);
            for(int i=0;i<5;i++)Tube(.335f+i*.035f,.348f+i*.035f,.072f,Graphite);
            Tube(.50f,.524f,.075f,Oxide);
            Tube(.524f,tip-.006f,.078f,Alloy);
            foreach(int sign in new[]{-1,1})
            {
                Tube(.128f,.344f,.041f,Graphite,.107f,.081f*sign);
                Tube(.149f,.284f,.044f,Alloy,.107f,.081f*sign);
                Tube(.29f,.312f,.043f,Oxide,.107f,.081f*sign);
                Tube(.34f,.35f,.029f,Charge,.107f,.081f*sign);
            }
        }
        else
        {
            // Rifle handguard, brake and a compact raised sight.
            Tube(.31f,tip,.025f,Graphite);
            Tube(.321f,.425f,.044f,Alloy);
            for(int i=0;i<4;i++)Tube(.326f+i*.024f,.336f+i*.024f,.046f,Gunmetal);
            Tube(.469f,tip-.006f,.033f,Gunmetal);
            Tube(.47f,.482f,.035f,Gold);
            b.Plate(0,.189f,.085f,.058f,.044f,.054f,.008f,Graphite);
            b.Plate(0,.189f,.056f,.044f,.029f,.008f,.004f,Charge);
        }
        float bore=role==FrontierRole.Technician?.051f:.019f;
        Tube(tip-.001f,tip+.001f,bore,Recess);
        Tube(tip+.001f,tip+.002f,bore*.68f,Glow);
    }

    // The same geometry is viewed from the shoulder and from the eyes.
    // All decoration uses the existing suit material and its vertex finishes.
    static void BuildEmitter(Builder b) => BuildEmitter(b,HeavyPilot.Role);
    static void BuildEmitter(Builder b, FrontierRole role)
    {
        var ivory = new Color32(230, 224, 206, 126);
        var slate = new Color32(57, 78, 91, 150);
        var brass = new Color32(207, 135, 57, 135);
        var deep = new Color32(16, 29, 42, 24);

        // Palm origin. Only this narrow dark stem passes through the fingers.
        b.Loft(Graphite, new Ring(0,.002f,-.024f,.013f,.064f,.006f),
            new Ring(0,.001f,-.015f,.019f,.072f,.008f),
            new Ring(0,.001f,.014f,.019f,.072f,.008f),
            new Ring(0,.001f,.024f,.012f,.064f,.005f));
        b.Plate(0,-.071f,0,.056f,.019f,.057f,.006f,slate);
        b.Plate(0,-.081f,0,.04f,.005f,.041f,.002f,brass);

        // A broad lower cradle gives the support palm a visible contact
        // surface. Its colour and recessed light echo the life-support pack.
        b.Loft(Graphite, new Ring(0,.065f,.071f,.031f,.013f,.009f),
            new Ring(0,.055f,.104f,.047f,.024f,.012f),
            new Ring(0,.053f,.208f,.051f,.023f,.013f),
            new Ring(0,.059f,.245f,.043f,.022f,.012f),
            new Ring(0,.071f,.266f,.030f,.012f,.008f));
        for (int s=-1; s<=1; s+=2)
        {
            b.Loft(ivory, new Ring(s*.042f,.048f,.098f,.007f,.009f,.004f),
                new Ring(s*.049f,.052f,.136f,.008f,.016f,.005f),
                new Ring(s*.051f,.053f,.218f,.007f,.016f,.005f),
                new Ring(s*.043f,.063f,.248f,.006f,.009f,.004f));
            for (int k=0;k<4;k++)
                b.Plate(s*(.057f+.00055f*k),.054f,.146f+.020f*k,.004f,.012f,.011f,.002f,k==3?Charge:slate);
        }

        // Deep recesses separate the two pale ceramic panels and central crown.
        b.Loft(Graphite, new Ring(0,.11f,-.108f,.041f,.035f,.017f),
            new Ring(0,.111f,-.074f,.055f,.051f,.020f),
            new Ring(0,.105f,.006f,.056f,.048f,.018f),
            new Ring(0,.108f,.113f,.047f,.05f,.015f),
            new Ring(0,.107f,.166f,.041f,.04f,.02f),
            new Ring(0,.107f,.191f,.021f,.02f,.009f));
        b.Loft(slate,new Ring(0,.121f,-.099f,.023f,.025f),
            new Ring(0,.128f,-.067f,.028f,.044f,.009f),
            new Ring(0,.121f,.067f,.026f,.047f,.009f),
            new Ring(0,.112f,.149f,.019f,.041f,.007f));
        b.Loft(deep,new Ring(0,.168f,-.071f,.015f,.004f,.002f),
            new Ring(0,.169f,-.059f,.018f,.006f,.003f),
            new Ring(0,.165f,.056f,.016f,.006f,.003f),
            new Ring(0,.154f,.115f,.01f,.004f,.002f));
        b.Loft(Glow,new Ring(0,.175f,-.053f,.003f,.0015f),
            new Ring(0,.174f,-.035f,.006f,.003f),
            new Ring(0,.171f,.05f,.005f,.0025f),
            new Ring(0,.162f,.088f,.001f,.001f));
        for (int i=0;i<3;i++)
        {
            float z=-.047f+i*.015f;
            b.Loft(i==2?brass:Alloy,new Ring(0,.175f-i*.0005f,z,.021f,.002f),
                new Ring(0,.175f-i*.0005f,z+.004f,.021f,.002f));
        }

        // Polar-star seal. A raised iris and inlaid segments keep the symbol
        // legible even when the scout occupies only a small fraction of the view.
        b.Loft(Enamel,new Ring(0,.112f,-.111f,.041f,.037f,.021f),
            new Ring(0,.112f,-.106f,.045f,.042f,.021f),
            new Ring(0,.112f,-.088f,.046f,.043f,.02f));
        b.Loft(deep,new Ring(0,.112f,-.114f,.036f,.033f,.018f),
            new Ring(0,.112f,-.11f,.039f,.036f,.018f));
        for(int i=0;i<16;i++)
        {
            float a = i * Mathf.PI / 8;
            float d = a + .334f;
            Vector3 Arc(float angle,float r) =>
                new Vector3(Mathf.Cos(angle)*r,.112f+Mathf.Sin(angle)*r,-.115f);
            b.Quad(Arc(a,.028f),Arc(a,.024f),Arc(d,.024f),Arc(d,.028f),i%4==0?Charge:brass);
        }
        for(int i=0;i<4;i++)
        {
            float a=i*Mathf.PI*.5f;
            Vector3 Star(float x, float y, float z) =>
                new Vector3(x*Mathf.Cos(a)-y*Mathf.Sin(a),.112f+x*Mathf.Sin(a)+y*Mathf.Cos(a),z);
            b.Quad(Star(0,0,-.118f),Star(.006f,.006f,-.116f),Star(.021f,0,-.115f),
                Star(.006f,-.006f,-.116f),Glow);
        }
        for(int sign=-1;sign<=1;sign+=2)
        {
            // Reflect the ornaments but keep winding consistent on each side.
            void Side(Vector3 a,Vector3 c,Vector3 d,Vector3 e,Color32 tint)
            {
                if(sign>0) b.Quad(a,c,d,e,tint); else b.Quad(e,d,c,a,tint);
            }
            Ring R(float x,float y,float z,float w,float h,float bevel) =>
                new Ring(x*sign,y,z,w,h,bevel);
            b.Loft(ivory, R(.034f,.121f,-.103f,.009f,.019f,.006f),
                R(.043f,.121f,-.076f,.016f,.041f,.01f),
                R(.046f,.119f,-.037f,.017f,.045f,.011f),
                R(.047f,.109f,.023f,.015f,.033f,.009f),
                R(.043f,.108f,.054f,.011f,.027f,.007f));
            b.Loft(ivory, R(.046f,.107f,.063f,.011f,.026f,.007f),
                R(.043f,.113f,.089f,.016f,.039f,.01f),
                R(.039f,.114f,.138f,.018f,.04f,.011f),
                R(.039f,.108f,.172f,.014f,.031f,.008f));
            b.Loft(brass, R(.044f,.113f,.094f,.016f,.041f,.01f),
                R(.044f,.113f,.107f,.016f,.042f,.01f));
            b.Loft(Glow, R(.041f,.111f,.054f,.011f,.021f,.006f),
                R(.041f,.111f,.063f,.011f,.021f,.006f));
            b.Loft(slate, R(.051f,.114f,-.074f,.008f,.016f,.004f),
                R(.056f,.115f,-.053f,.009f,.021f,.004f),
                R(.056f,.107f,.009f,.009f,.017f,.004f),
                R(.052f,.102f,.031f,.009f,.011f,.004f));
            // Paired ochre chevrons repeat the sleeve insignia.
            for(int j=0;j<2;j++)
            {
                float z=-.049f+j*.018f;
                Vector3 S(float y,float t) => new Vector3(sign*.0655f,y,z+t);
                Side(S(.1f,0),S(.125f,.011f),S(.125f,.02f),S(.1f,.009f),Gold);
            }
            for(int j=0;j<3;j++)
            {
                float z=-.064f+j*.011f;
                float h=.163f+j*.0006f;
                Vector3 P(float x,float t) => new Vector3(sign*x,h,z+t);
                Side(P(.034f,0),P(.034f,.005f),P(.049f,.008f),P(.049f,.003f),j==0?Charge:Graphite);
            }
            // Swept leaves leave the jewel visible from above and from the sides.
            b.Loft(slate, R(.035f,.11f,.15f,.019f,.031f,.012f),
                R(.044f,.109f,.199f,.015f,.033f,.01f),
                R(.052f,.114f,.249f,.013f,.027f,.008f),
                R(.047f,.114f,.307f,.011f,.022f,.007f),
                R(.033f,.107f,.348f,.007f,.011f,.004f));
            b.Loft(ivory, R(.046f,.13f,.176f,.009f,.009f,.004f),
                R(.048f,.131f,.207f,.013f,.016f,.007f),
                R(.053f,.132f,.253f,.012f,.012f,.006f),
                R(.049f,.128f,.304f,.011f,.011f,.005f),
                R(.04f,.119f,.335f,.006f,.006f,.002f));
            b.Loft(Glow, R(.032f,.13f,.19f,.003f,.004f,.001f),
                R(.038f,.133f,.247f,.004f,.004f,.001f),
                R(.035f,.128f,.3f,.003f,.004f,.001f),
                R(.03f,.116f,.333f,.002f,.003f,.001f));
            b.Loft(brass, R(.046f,.113f,.311f,.012f,.024f,.006f),
                R(.041f,.111f,.325f,.011f,.02f,.006f));
        }

        // Socket remains visible while the magazine is out.
        b.Plate(0,.045f,.084f,.073f,.035f,.09f,.008f,Gunmetal);
        b.Plate(0,.027f,.084f,.059f,.005f,.078f,.002f,Recess);
        if(role!=FrontierRole.Medic)
        {
            Barrel(b,role);
            return;
        }
        // Four broken arcs frame the crystal without covering the open top.
        // All of the facets and insets stay in the same opaque draw call.
        for (int sector=0;sector<4;sector++)
        {
            Vector3 Arc(float t,float radius,float depth)
            {
                float a=(sector*90+11+68*t)*Mathf.Deg2Rad;
                return new Vector3(Mathf.Cos(a)*radius,.108f+Mathf.Sin(a)*radius,depth);
            }
            for (int v=0;v<4;v++)
            {
                float l=v*.25f, r=l+.25f;
                Vector3 p=Arc(l,.062f,.262f), q=Arc(r,.062f,.262f);
                Vector3 u=Arc(l,.079f,.262f), w=Arc(r,.079f,.262f);
                Vector3 c=Arc(l,.062f,.285f), d=Arc(r,.062f,.285f);
                Vector3 e=Arc(l,.079f,.285f), f=Arc(r,.079f,.285f);
                b.Quad(p,q,w,u,slate);
                b.Quad(c,e,f,d,brass);
                b.Quad(p,c,d,q,Glow);
                b.Quad(u,w,f,e,ivory);
                b.Quad(Arc(l,.067f,.261f),Arc(r,.067f,.261f),
                    Arc(r,.074f,.261f),Arc(l,.074f,.261f),v==0?Charge:Glow);
                if(v==0)b.Quad(p,u,e,c,brass);
                if(v==3)b.Quad(q,d,f,w,brass);
            }
        }

        // Separate facets catch the light independently. The star crystal and
        // cyan filaments are part of the same mesh as the opaque shell.
        var ice = new Color32(126,248,255,140);
        var lagoon = new Color32(18,158,174,128);
        var ocean = new Color32(10,78,112,131);
        for (int i=0;i<8;i++)
        {
            Vector3 Jewel(int n,float r,float z)
            {
                float a=n*Mathf.PI*.25f;
                return new Vector3(Mathf.Cos(a)*r,.107f+Mathf.Sin(a)*r*1.25f,z);
            }
            int j=i+1;
            float cutA=(i%2==0?.248f:.268f);
            float cutB=(j%2==0?.248f:.268f);
            Vector3 a=Jewel(i,.028f,cutA), c=Jewel(j,.028f,cutB);
            b.Quad(Jewel(i,.002f,.2f),Jewel(j,.002f,.2f),c,a,i%2==0?Glow:lagoon);
            b.Quad(a,c,Jewel(j,.019f,.305f),Jewel(i,.019f,.305f),i%3==0?Glow:i%2==0?ocean:ice);
            b.Quad(Jewel(i,.019f,.305f),Jewel(j,.019f,.305f),Jewel(j,.001f,.36f),
                Jewel(i,.001f,.36f),i%2==0?Glow:lagoon);
        }
    }
}
}
