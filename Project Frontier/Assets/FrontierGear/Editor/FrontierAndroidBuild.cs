#if UNITY_EDITOR
using System;
using System.IO;
using System.Linq;
using UnityEditor;
using UnityEditor.Build.Reporting;
using UnityEngine;

namespace Frontier.Tools
{
    // One reproducible, non-development APK. No cheat or debugging flags.
    internal static class FrontierAndroidBuild
    {
        const string Entry="Frontier/Zbuduj APK testowe";
        const string Pending="Frontier.Apk.Pending";
        const string Campaign="Assets/Scenes/Mapa_2_Hangar.unity";

        [MenuItem(Entry,true)]
        static bool Ready()=>!EditorApplication.isPlayingOrWillChangePlaymode &&
            !EditorApplication.isCompiling && !BuildPipeline.isBuildingPlayer && !SessionState.GetBool(Pending,false);

        [MenuItem(Entry)]
        public static void Build()
        {
            if(!Ready())return;
            if(!BuildPipeline.IsBuildTargetSupported(BuildTargetGroup.Android,BuildTarget.Android))
                throw new InvalidOperationException("Brak modułu Android Build Support");
            if(EditorUserBuildSettings.activeBuildTarget==BuildTarget.Android){Package();return;}
            Debug.Log("Frontier / APK / Switching to Android");
            SessionState.SetBool(Pending,true);
            if(!EditorUserBuildSettings.SwitchActiveBuildTarget(BuildTargetGroup.Android,BuildTarget.Android))
            {
                SessionState.EraseBool(Pending);
                throw new InvalidOperationException("Frontier / APK / Target switch failed");
            }
            Resume();
        }

        [InitializeOnLoadMethod]
        static void Resume()
        {
            if(!SessionState.GetBool(Pending,false))return;
            EditorApplication.update-=WhenReady;
            EditorApplication.update+=WhenReady;
        }
        static void WhenReady()
        {
            if(EditorApplication.isUpdating || EditorApplication.isCompiling || BuildPipeline.isBuildingPlayer)return;
            EditorApplication.update-=WhenReady;
            SessionState.EraseBool(Pending);
            if(EditorApplication.isPlayingOrWillChangePlaymode || EditorUtility.scriptCompilationFailed ||
                EditorUserBuildSettings.activeBuildTarget!=BuildTarget.Android)
            {
                Debug.LogError("Frontier / APK / Recompile the project for Android before building");
                return;
            }
            Package();
        }
        static void Package()
        {
            if(PlayerSettings.Android.useCustomKeystore)
                throw new InvalidOperationException("Test APK requires the default debug signing key.");
            var scenes=EditorBuildSettings.scenes.Where(s=>s.enabled).Select(s=>s.path).ToArray();
            if(scenes.Length==0 || scenes[0]!=Campaign)throw new InvalidOperationException("Frontier / APK / missing launch scene");
            string folder=Path.GetFullPath("Builds/Android");
            Directory.CreateDirectory(folder);
            string file=Path.Combine(folder,"Frontier-Tank-"+DateTime.Now.ToString("yyyyMMdd-HHmmss")+".apk");
            bool bundle=EditorUserBuildSettings.buildAppBundle;
            bool export=EditorUserBuildSettings.exportAsGoogleAndroidProject;
            bool split=PlayerSettings.Android.buildApkPerCpuArchitecture;
            try
            {
                EditorUserBuildSettings.buildAppBundle=false;
                EditorUserBuildSettings.exportAsGoogleAndroidProject=false;
                PlayerSettings.Android.buildApkPerCpuArchitecture=false;
                var args=new BuildPlayerOptions {
                    scenes=scenes,locationPathName=file,target=BuildTarget.Android,targetGroup=BuildTargetGroup.Android,
                    options=BuildOptions.CompressWithLz4HC,extraScriptingDefines=new[]{"FRONTIER_FPS"}
                };
                Debug.Log("Frontier / APK / Build started / "+file);
                var report=BuildPipeline.BuildPlayer(args);
                if(report.summary.result!=BuildResult.Succeeded || !File.Exists(file))
                    throw new InvalidOperationException("Frontier / APK / "+report.summary.result+" / errors "+report.summary.totalErrors);
                Debug.Log("Frontier / APK / OK / "+file+" / "+new FileInfo(file).Length+" bytes");
            }
            finally
            {
                EditorUserBuildSettings.buildAppBundle=bundle;
                EditorUserBuildSettings.exportAsGoogleAndroidProject=export;
                PlayerSettings.Android.buildApkPerCpuArchitecture=split;
            }
        }
    }
}
#endif
