import unreal as u
from pathlib import Path
lines=[]
for n in dir(u):
    if not (n=='DynamicMesh' or n.startswith('GeometryScript')):continue
    for m in dir(getattr(u,n)):
        if m not in ['append_box','append_cylinder','append_sphere_lat_long','set_mesh_constant_vertex_color','create_new_static_mesh_asset_from_mesh','append_mesh','get_mesh_vertex_colors','get_triangle_count','get_vertex_count','set_mesh_vertex_colors','get_mesh_info_string','reset','get_mesh_has_vertex_colors','get_has_vertex_colors']:continue
        lines.append(n+'.'+m+' '+((getattr(getattr(getattr(u,n),m),'__doc__','') or '').splitlines() or [''])[0])
for n in ['GeometryScriptPrimitiveOptions','GeometryScriptCreateNewStaticMeshAssetOptions','GeometryScriptMeshSelection','GeometryScriptPrimitiveOriginMode','GeometryScriptCopyMeshToAssetOptions','DynamicMesh']:
    o=getattr(u,n,None)
    if o: lines.append(n+' '+','.join(m for m in dir(o) if not m.startswith('_'))[:420])
(Path(u.Paths.convert_relative_path_to_full(u.Paths.project_saved_dir())).parent.parent/'geom.txt').write_text('\n'.join(lines),encoding='utf8')
u.log('FRONTIER_GEOMETRY '+str(len(lines)))
