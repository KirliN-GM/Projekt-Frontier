import unreal as u
from pathlib import Path
lines=[]
for n in ['BlueprintEditorLibrary','BlueprintGraphPinLibrary','BlueprintGraphNodeLibrary','BlueprintGraphLibrary','EdGraphPin','EdGraph','EdGraphNode','SubobjectDataBlueprintFunctionLibrary','SubobjectDataSubsystem','GameModeBase','Actor','BlueprintNode','BlueprintGraphNode']:
    cls=getattr(u,n,None)
    if not cls: continue
    for m in dir(cls):
        if m.startswith('_') or (n=='Actor' and 'component' not in m) or (n=='GameModeBase' and 'pawn' not in m): continue
        lines.append(n+'.'+m+' '+((getattr(getattr(cls,m),'__doc__','') or '').splitlines() or [''])[0])
lines.append(','.join(n for n in dir(u) if 'Graph' in n and ('Blueprint' in n or 'GraphPin' in n)))
(Path(u.Paths.convert_relative_path_to_full(u.Paths.project_saved_dir())).parent.parent/'ref.txt').write_text('\n'.join(lines),encoding='utf8')
u.log('FRONTIER_REF '+str(len(lines)))
