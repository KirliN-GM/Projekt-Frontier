import unreal as u
for cls,fil in [(u.Actor,'component'),(u.InstancedStaticMeshComponent,'register|instance'),(u.BlueprintEditorLibrary,'component|subobj|blueprint'),(u.EditorLoadingAndSavingUtils,'map'),(u.SubobjectDataSubsystem,'subobject|root|actor'),(u,'InstancedStaticMeshActor|PackedLevel|ComponentEditor|InstanceActor|InstancedActor|LevelInstanceEditor|ISMActor|ISMPartitionActor'),(u.EditorActorSubsystem,'component|spawn'),(u.SubobjectDataBlueprintFunctionLibrary,'object|root'),(u.MaterialEditingLibrary,'vector|parameter')]:
    import re
    u.log('REFLECT '+getattr(cls,'__name__','?')+' '+','.join(x for x in dir(cls) if re.search(fil,x)))
u.log('REFLECT params '+str(u.MaterialEditingLibrary.get_vector_parameter_names(u.load_asset('/Engine/BasicShapes/BasicShapeMaterial'))))
w=u.EditorLoadingAndSavingUtils.new_blank_map(False)
u.log('REFLECT world '+str(w))
