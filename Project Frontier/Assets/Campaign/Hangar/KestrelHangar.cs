namespace Frontier.Campaign
{
using TMPro;
using UnityEngine;
using UnityEngine.UI;
using S=OrbitGraphic.Style;
using A=TMPro.TextAlignmentOptions;

public sealed partial class SoloMenu
{
    void KestrelHangar()
    {
        const float left=-317,right=608;
        Mark(S.Panel,left,-50,1200,494,Ink,Trim);
        var photo=Node("Kestrel.View",left,-50,1152,480).gameObject;
        var image=photo.AddComponent<RawImage>();
        image.raycastTarget=true;
        var studio=photo.AddComponent<KestrelStudio>();
        studio.StartInspection();

        Button accept=null;
        TextMeshProUGUI caption=null;
        var views=new Button[3];
        var labels=new[]{T("KADŁUB","HULL"),T("ŁADOWNIA","CARGO HOLD"),T("KOKPIT","COCKPIT")};
        var schemes=FrontierShuttle.Paints;
        var finishes=new Button[schemes.Length];
        var saved=new TextMeshProUGUI[schemes.Length];
        for(int i=0;i<views.Length;i++)
        {
            int k=i;
            views[i]=Press("Kestrel.Camera."+k,labels[k],left+(k-1)*403,250,391,90,()=>{
                studio.SetView(k);
                Refresh();
            },false,false,31);
        }
        Mark(S.Panel,left,-258,560,51,new Color32(4,17,29,220),Trim);
        Type(T("Przeciągnij, aby zmienić widok","Drag to change the view"),left,-258,536,45,24,Pale,A.Center,false);
        Mark(S.Panel,right,250,611,90,Ink,Trim);
        Type("KESTREL  07",right-112,249,322,67,40,White,A.MidlineLeft,true,3);
        Type(T("MALOWANIE","LIVERY"),right+151,249,239,60,27,Aqua,A.MidlineRight,true,3);
        for(int i=0;i<schemes.Length;i++)
        {
            int k=i;
            float y=161-i*80;
            finishes[i]=Press("Kestrel.Paint."+k,"",right,y,611,72,()=>{
                studio.Finish(k);
                Refresh();
            });
            var scheme=schemes[i];
            Bar(right-219,y,105,38,scheme.Body);
            Bar(right-199,y,12,38,scheme.Trim);
            Bar(right-179,y,22,38,scheme.Accent);
            Type(scheme.Name,right-4,y,277,49,32,White);
            saved[i]=Type(T("AKTYWNE","IN USE"),right+199,y,146,50,21,Aqua,A.MidlineRight,true,2);
        }
        accept=Press("Kestrel.Apply","",right,-251,611,90,()=>{
            FrontierShuttle.SavePaint(studio.Colour);
            Refresh();
        },false,true);
        accept.transition=Selectable.Transition.None;
        caption=Type("",right,-251,542,65,31,Shadow,A.Center,true,2);
        void Refresh()
        {
            static void Select(Button key,bool selected)
            {
                var outline=(OrbitGraphic)key.targetGraphic;
                outline.edge=selected?Aqua:Trim;
                outline.color=selected?new Color32(9,65,75,238):Glass;
                outline.SetVerticesDirty();
            }
            int active=FrontierShuttle.SavedPaint;
            for(int j=0;j<views.Length;j++)Select(views[j],studio.View==j);
            for(int j=0;j<finishes.Length;j++)
            {
                Select(finishes[j],studio.Colour==j);
                saved[j].gameObject.SetActive(j==active);
            }
            bool changed=active!=studio.Colour;
            accept.interactable=changed;
            accept.targetGraphic.color=changed?Gold:Glass;
            ((OrbitGraphic)accept.targetGraphic).edge=changed?Gold:Trim;
            caption.color=changed?Shadow:Aqua;
            caption.text=changed?T("ZASTOSUJ MALOWANIE","APPLY LIVERY"):T("MALOWANIE AKTYWNE","LIVERY IN USE");
        }
        Refresh();
    }

#if UNITY_EDITOR
    internal void VerifyHangar()
    {
        static void Check(bool success,string item)
        {
            if(!success)throw new System.InvalidOperationException("Frontier / Hangar / "+item);
        }
        void Tap(string id)
        {
            var key=stage.Find(id);
            Check(key,id);
            var button=key.GetComponent<Button>();
            Check(button && button.interactable,id);
            button.onClick.Invoke();
        }
        int saved=FrontierShuttle.SavedPaint;
        int original=tab;
        try
        {
            Draw(7);
            Tap("Base.Hangar");
            var viewer=stage.Find("Kestrel.View");
            Check(tab==12 && viewer,"hangar page");
            var studio=viewer.GetComponent<KestrelStudio>();
            Check(studio && studio.Colour==saved && viewer.GetComponent<RawImage>().texture,"paint / render target");
            for(int i=0;i<3;i++)
            {
                Tap("Kestrel.Camera."+i);
                Check(studio.View==i,"camera "+i);
            }
            for(int i=0;i<FrontierShuttle.Paints.Length;i++)
            {
                Tap("Kestrel.Paint."+i);
                Check(studio.Colour==i && FrontierShuttle.SavedPaint==saved,"preview isolation "+i);
                var apply=stage.Find("Kestrel.Apply").GetComponent<Button>();
                Check(apply.interactable==(i!=saved),"apply guard "+i);
            }
            Tap("Deck.Back");
            Check(tab==7 && !studio.isActiveAndEnabled && FrontierShuttle.SavedPaint==saved,"leave hangar");
            Debug.Log("Frontier / Hangar / OK / Kestrel, 3 views, 5 liveries, preview isolation and return");
        }
        finally {Draw(original);}
    }
#endif
}
}
