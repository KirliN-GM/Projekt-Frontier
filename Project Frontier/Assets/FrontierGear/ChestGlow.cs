using UnityEngine;
using UnityEngine.UI;

public sealed class ChestGlow : RawImage
{
    public override Texture mainTexture => Texture2D.whiteTexture;

    protected override void OnPopulateMesh(VertexHelper vh)
    {
        vh.Clear();
        var r=rectTransform.rect;
        vh.AddVert(Vector3.zero,Color.Lerp(color,Color.white,.72f),Vector2.zero);
        for(int ring=1;ring<=2;ring++)
        {
            var tint=color;
            if(ring==2) tint.a=0;
            for(int i=0;i<48;i++)
            {
                float a=i*Mathf.PI/24;
                vh.AddVert(new Vector3(Mathf.Cos(a)*r.width,Mathf.Sin(a)*r.height)*(ring==1?.13f:.5f),tint,Vector2.zero);
            }
        }
        for(int i=1;i<=48;i++)
        {
            int next=1+i%48;
            vh.AddTriangle(0,next,i);
            vh.AddTriangle(i,next,next+48);
            vh.AddTriangle(i,next+48,i+48);
        }
    }
}
