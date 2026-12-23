import unreal
EAL = unreal.EditorAssetLibrary
for p in ("/Game/Real3D/Characters/Anims/SK_Rana_Verma/RTG_MM_Idle",
          "/Game/Real3D/Characters/Anims/SK_Rana_Verma/RTG_MF_Unarmed_Walk_Fwd",
          "/Game/Real3D/Characters/Anims/SK_NPC_Kurta/RTG_MM_Idle"):
    a = EAL.load_asset(p)
    if a:
        unreal.log(f"[ANIM] {a.get_name()} len={a.get_play_length():.3f}s frames={a.get_number_of_sampled_keys()} skel={a.get_skeleton().get_name() if a.get_skeleton() else 'NONE'}")
    else:
        unreal.log(f"[ANIM] MISSING {p}")
