#if UNITY_EDITOR
namespace Frontier.Campaign
{
using System.Collections;
using System.IO;
using UnityEditor;
using UnityEngine;
using UnityEngine.UI;

public sealed partial class SoloMenu
{
    const string Gallery="Frontier/Galeria misji";
    [MenuItem(Gallery,true)]
    static bool CanPhotograph()=>CanSurvey();
    [MenuItem(Gallery)]
    static void GalleryTour()
    {
        if(CanSurvey())MissionTravel.VerifyMaps(true);
    }

    internal void PreviewQuote()
    {
        Draw(7);
        stage.Find("Base.Plan").GetComponent<Button>().onClick.Invoke();
        stage.Find("Base.Forecast").GetComponent<Button>().onClick.Invoke();
    }
}

public sealed partial class MissionHud
{
    bool photo;
    internal void ForGallery(float z)
    {
        photo=true;
        FieldJobs.Current.GalleryMarkers=true;
        var ship=GetComponent<ShipMission>();
        if(ship)Show(1,0,ship.Required,false,null,false);
        else Show(1,0,MissionTravel.Map==2?KhepriRoute.ToArena(z-DuneWorld.Origin):Mathf.CeilToInt(FieldJobs.Current.Range),false,null,false);
        if(MissionTravel.Map>=4)Guidance(FieldJobs.Current,false);
    }
}

public sealed partial class MissionTravel
{
    string album;
    IEnumerator Picture(string label)
    {
        yield return null;
        yield return new WaitForEndOfFrame();
        var snap=ScreenCapture.CaptureScreenshotAsTexture();
        try { File.WriteAllBytes(Path.Combine(album,"Frontier-"+label+".png"),snap.EncodeToPNG()); }
        finally { if(snap)Destroy(snap); }
    }

    // Only on explicit request. Capture the actual preview without confirming a purchase.
    IEnumerator PhotographQuote()
    {
        album=Path.Combine(Application.temporaryCachePath,"Misje-"+System.DateTime.Now.ToString("yyyyMMdd-HHmmss"));
        Directory.CreateDirectory(album);
        Debug.Log("Frontier / Gallery / "+album);
        FindAnyObjectByType<SoloMenu>().PreviewQuote();
        yield return null;
        yield return Picture("Koszty");
    }

    IEnumerator PhotographBay(int i)
    {
        var rig=FindAnyObjectByType<HangarCamera>();
        var lens=rig.GetComponent<Camera>();
        var actor=rig.player;
        var p=i==1?actor.position:FindAnyObjectByType<FieldBays>().Sample;
        if(i>1)
        {
            rig.enabled=false;
            actor.SetPositionAndRotation(p+new Vector3(0,1.05f,-3.3f),Quaternion.identity);
            Physics.SyncTransforms();
            lens.fieldOfView=51;
            lens.transform.position=p+new Vector3(.3f,9.7f,-8.8f);
            lens.transform.LookAt(p+new Vector3(0,.35f,-1.2f));
        }
        FindAnyObjectByType<MissionHud>().ForGallery(actor.position.z);
        yield return Picture($"{i:00}-{Name(i)}");
        if(i!=2 && i!=4 && i!=8)yield break;

        // A brief camera-only close-up in the same scene, without the overlay.
        var shot=new RenderTexture(1600,900,24,RenderTextureFormat.ARGB32);
        var previous=lens.targetTexture;
        try
        {
            actor.position=p-Vector3.forward*10+Vector3.up;
            lens.targetTexture=shot;
            lens.fieldOfView=34;
            lens.transform.position=p+new Vector3(.45f,2.4f,-5.7f);
            lens.transform.LookAt(p+new Vector3(0,1,0));
            yield return null;
            yield return new WaitForEndOfFrame();
            var before=RenderTexture.active;
            var frame=new Texture2D(shot.width,shot.height,TextureFormat.RGB24,false);
            try
            {
                RenderTexture.active=shot;
                frame.ReadPixels(new Rect(0,0,shot.width,shot.height),0,0);
                frame.Apply();
                File.WriteAllBytes(Path.Combine(album,$"Frontier-Zbiorniki-{i:00}.png"),frame.EncodeToPNG());
            }
            finally { RenderTexture.active=before;Destroy(frame); }
        }
        finally
        {
            if(lens)lens.targetTexture=previous;
            shot.Release();
            Destroy(shot);
        }
    }
}
}
#endif
