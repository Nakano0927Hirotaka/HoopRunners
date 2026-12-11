# -*- coding: utf-8 -*-
"""
マップ生成（BP_MapGenerator）が壊れていないかを確かめる（2026-12-10 作り直し。担当 Kaneko）。
使い方: レベルに BP_MapGenerator を 1 つ置く → ツール → Python スクリプトを実行 → このファイルを選ぶ。
結果は「出力ログ」に [MapCheck] で出る。シード 6 つで Generate し、次の物を 2026-12-10 時点の値（下の EXPECT）と比べる。
  マス目・置き場などの変数・ISM ごとの数と置き方・生成で置いたアクタ（鍵部屋のドア・檻）の種類と数と置き方
最後に Seed・ShowCeiling を元に戻して Generate し直す。何も保存しない（レベルは変更扱いになるので、要らなければ保存しない）。
"""
import hashlib
import json
import unreal

BP_CLASS_PREFIX = "BP_MapGenerator"
CHECK_SHOW_CEILING = False        # 基準の値は、天井なしで取った
VAR_NAMES = ("AncRoom", "AncKind", "AncX", "AncY", "AncYaw", "RoomMinX", "RoomMinY", "RoomSize", "RoomIsKey", "JailRoom", "PatUsed")
HASH_LEN = 12
EXPECT = {
 "123456": {
  "Grid": "7ffdf8fb85c3",
  "Vars": "b4caae31d9b9",
  "ISM": {
   "ISM_BorderWall": [
    160,
    "6c348156285c"
   ],
   "ISM_RoomWall": [
    274,
    "a1a58a3db348"
   ],
   "ISM_PathWall": [
    270,
    "30c9931f705f"
   ],
   "ISM_RoomFloor": [
    418,
    "1deca9f98c02"
   ],
   "ISM_PathFloor": [
    559,
    "d26ce7b1146b"
   ],
   "ISM_Door": [
    0,
    "da39a3ee5e6b"
   ],
   "ISM_LineCyan": [
    48,
    "280b85c42464"
   ],
   "ISM_LineMagenta": [
    88,
    "06c6fee4bd27"
   ],
   "ISM_LineYellow": [
    72,
    "bc7f0a844799"
   ],
   "ISM_LineGreen": [
    96,
    "e7cabf1b6c9e"
   ],
   "ISM_LineWhite": [
    1390,
    "3266789e1306"
   ],
   "ISM_LineBorder": [
    312,
    "4132cff62ac6"
   ],
   "ISM_Ceiling": [
    0,
    "da39a3ee5e6b"
   ],
   "ISM_F_Locker_Closed": [
    316,
    "26bde5d4a56f"
   ],
   "ISM_F_Locker_Open": [
    56,
    "daa3f36dc371"
   ],
   "ISM_F_Server_Rack": [
    904,
    "542055a24215"
   ],
   "ISM_F_Desk": [
    108,
    "9981bd0c5725"
   ],
   "ISM_F_Chair": [
    108,
    "39a2fc7bf2f2"
   ],
   "ISM_F_Chair_Fallen": [
    0,
    "da39a3ee5e6b"
   ],
   "ISM_F_Crate_Large": [
    0,
    "da39a3ee5e6b"
   ],
   "ISM_F_Crate_Small": [
    12,
    "ed67fb1e9ad9"
   ],
   "ISM_F_Drum": [
    10,
    "484646976734"
   ],
   "ISM_F_Shelf": [
    17,
    "40f74219dcfc"
   ],
   "ISM_F_Cart": [
    6,
    "3b5468338c8b"
   ],
   "ISM_F_Server_Rack_Leds": [
    904,
    "542055a24215"
   ],
   "ISM_F_Desk_Screen": [
    108,
    "9981bd0c5725"
   ]
  },
  "Spawned": {
   "BP_EscapeHatch_MapGen_C": [
    1,
    "2e5b862d8882"
   ],
   "BP_Cage_C": [
    1,
    "e73e35bd8c9d"
   ],
   "BP_ExitDoor_C": [
    8,
    "97503e503ec3"
   ]
  }
 },
 "1": {
  "Grid": "a26ea2a7cd87",
  "Vars": "93169484dd09",
  "ISM": {
   "ISM_BorderWall": [
    160,
    "6c348156285c"
   ],
   "ISM_RoomWall": [
    250,
    "ed61b3c28532"
   ],
   "ISM_PathWall": [
    300,
    "0bd754b0c81a"
   ],
   "ISM_RoomFloor": [
    393,
    "0b854550c4de"
   ],
   "ISM_PathFloor": [
    578,
    "826a29b0a98a"
   ],
   "ISM_Door": [
    0,
    "da39a3ee5e6b"
   ],
   "ISM_LineCyan": [
    60,
    "abc7c7a2f9ea"
   ],
   "ISM_LineMagenta": [
    56,
    "c1ee79e655bb"
   ],
   "ISM_LineYellow": [
    120,
    "056a2bf3b7bf"
   ],
   "ISM_LineGreen": [
    68,
    "46ce3d12ed90"
   ],
   "ISM_LineWhite": [
    1256,
    "377a4f6a8839"
   ],
   "ISM_LineBorder": [
    312,
    "4132cff62ac6"
   ],
   "ISM_Ceiling": [
    0,
    "da39a3ee5e6b"
   ],
   "ISM_F_Locker_Closed": [
    62,
    "e4807788878a"
   ],
   "ISM_F_Locker_Open": [
    1,
    "2db1fc70ea7c"
   ],
   "ISM_F_Server_Rack": [
    644,
    "703aa506a84d"
   ],
   "ISM_F_Desk": [
    12,
    "2deed6a83fee"
   ],
   "ISM_F_Chair": [
    12,
    "31cc73628fc2"
   ],
   "ISM_F_Chair_Fallen": [
    0,
    "da39a3ee5e6b"
   ],
   "ISM_F_Crate_Large": [
    0,
    "da39a3ee5e6b"
   ],
   "ISM_F_Crate_Small": [
    28,
    "ee7c039c12bb"
   ],
   "ISM_F_Drum": [
    20,
    "c03ce4c5a8dc"
   ],
   "ISM_F_Shelf": [
    100,
    "5d5db9459c18"
   ],
   "ISM_F_Cart": [
    0,
    "da39a3ee5e6b"
   ],
   "ISM_F_Server_Rack_Leds": [
    644,
    "703aa506a84d"
   ],
   "ISM_F_Desk_Screen": [
    12,
    "2deed6a83fee"
   ]
  },
  "Spawned": {
   "BP_EscapeHatch_MapGen_C": [
    1,
    "97c0e62132f6"
   ],
   "BP_Cage_C": [
    1,
    "dc8e7201b719"
   ],
   "BP_ExitDoor_C": [
    7,
    "e168e14148b5"
   ]
  }
 },
 "2": {
  "Grid": "1cd90417bbdd",
  "Vars": "a240e417954a",
  "ISM": {
   "ISM_BorderWall": [
    160,
    "6c348156285c"
   ],
   "ISM_RoomWall": [
    263,
    "4341a720cb9d"
   ],
   "ISM_PathWall": [
    320,
    "637ca38654f0"
   ],
   "ISM_RoomFloor": [
    331,
    "19269c48756d"
   ],
   "ISM_PathFloor": [
    607,
    "545fc495228b"
   ],
   "ISM_Door": [
    0,
    "da39a3ee5e6b"
   ],
   "ISM_LineCyan": [
    48,
    "f0e20a4d7db5"
   ],
   "ISM_LineMagenta": [
    92,
    "4923ee22af40"
   ],
   "ISM_LineYellow": [
    112,
    "6ff3b28e4927"
   ],
   "ISM_LineGreen": [
    56,
    "4f0abbb87d71"
   ],
   "ISM_LineWhite": [
    1384,
    "a804b294015d"
   ],
   "ISM_LineBorder": [
    312,
    "4132cff62ac6"
   ],
   "ISM_Ceiling": [
    0,
    "da39a3ee5e6b"
   ],
   "ISM_F_Locker_Closed": [
    304,
    "4d64732ed093"
   ],
   "ISM_F_Locker_Open": [
    58,
    "0a0255b5ff84"
   ],
   "ISM_F_Server_Rack": [
    200,
    "27b89cafc69b"
   ],
   "ISM_F_Desk": [
    140,
    "0b025580aace"
   ],
   "ISM_F_Chair": [
    140,
    "0c430038dff4"
   ],
   "ISM_F_Chair_Fallen": [
    0,
    "da39a3ee5e6b"
   ],
   "ISM_F_Crate_Large": [
    0,
    "da39a3ee5e6b"
   ],
   "ISM_F_Crate_Small": [
    10,
    "012c561c4bc1"
   ],
   "ISM_F_Drum": [
    5,
    "40ea0c5fef31"
   ],
   "ISM_F_Shelf": [
    44,
    "2b48d92b868d"
   ],
   "ISM_F_Cart": [
    9,
    "46b64033e48e"
   ],
   "ISM_F_Server_Rack_Leds": [
    200,
    "27b89cafc69b"
   ],
   "ISM_F_Desk_Screen": [
    140,
    "0b025580aace"
   ]
  },
  "Spawned": {
   "BP_EscapeHatch_MapGen_C": [
    1,
    "e93ef8e23bdd"
   ],
   "BP_Cage_C": [
    1,
    "77b98a403418"
   ],
   "BP_ExitDoor_C": [
    9,
    "88203c1ecbcc"
   ]
  }
 },
 "3": {
  "Grid": "1645a51c5279",
  "Vars": "905cc2296c1e",
  "ISM": {
   "ISM_BorderWall": [
    160,
    "6c348156285c"
   ],
   "ISM_RoomWall": [
    271,
    "933259764c8f"
   ],
   "ISM_PathWall": [
    272,
    "e961f559b3a2"
   ],
   "ISM_RoomFloor": [
    418,
    "19827d1f8e26"
   ],
   "ISM_PathFloor": [
    560,
    "b9f3184e27f7"
   ],
   "ISM_Door": [
    0,
    "da39a3ee5e6b"
   ],
   "ISM_LineCyan": [
    84,
    "b8921ecab92b"
   ],
   "ISM_LineMagenta": [
    88,
    "1a1805e220d8"
   ],
   "ISM_LineYellow": [
    72,
    "25f3c5cfb290"
   ],
   "ISM_LineGreen": [
    72,
    "a9b063f724e3"
   ],
   "ISM_LineWhite": [
    1406,
    "213d55af99d2"
   ],
   "ISM_LineBorder": [
    312,
    "4132cff62ac6"
   ],
   "ISM_Ceiling": [
    0,
    "da39a3ee5e6b"
   ],
   "ISM_F_Locker_Closed": [
    402,
    "f0b2e98e2dda"
   ],
   "ISM_F_Locker_Open": [
    74,
    "d6a2ddf605e1"
   ],
   "ISM_F_Server_Rack": [
    128,
    "fa94a3d04bb3"
   ],
   "ISM_F_Desk": [
    108,
    "54a5fcbf5a03"
   ],
   "ISM_F_Chair": [
    112,
    "aefad0b7b846"
   ],
   "ISM_F_Chair_Fallen": [
    0,
    "da39a3ee5e6b"
   ],
   "ISM_F_Crate_Large": [
    0,
    "da39a3ee5e6b"
   ],
   "ISM_F_Crate_Small": [
    34,
    "31be9a407788"
   ],
   "ISM_F_Drum": [
    20,
    "614f19d039a4"
   ],
   "ISM_F_Shelf": [
    119,
    "342f9e90960d"
   ],
   "ISM_F_Cart": [
    6,
    "11d0f8ab5c4d"
   ],
   "ISM_F_Server_Rack_Leds": [
    128,
    "fa94a3d04bb3"
   ],
   "ISM_F_Desk_Screen": [
    108,
    "54a5fcbf5a03"
   ]
  },
  "Spawned": {
   "BP_EscapeHatch_MapGen_C": [
    1,
    "5694b5a8f234"
   ],
   "BP_Cage_C": [
    1,
    "77b98a403418"
   ],
   "BP_ExitDoor_C": [
    8,
    "e8361ddbac3f"
   ]
  }
 },
 "777": {
  "Grid": "36c66b913386",
  "Vars": "e49ced8ef209",
  "ISM": {
   "ISM_BorderWall": [
    160,
    "6c348156285c"
   ],
   "ISM_RoomWall": [
    318,
    "d14201318cda"
   ],
   "ISM_PathWall": [
    213,
    "b65225ed4518"
   ],
   "ISM_RoomFloor": [
    468,
    "b66ff6cbe80c"
   ],
   "ISM_PathFloor": [
    522,
    "25fa0e16d232"
   ],
   "ISM_Door": [
    0,
    "da39a3ee5e6b"
   ],
   "ISM_LineCyan": [
    84,
    "514887d60b98"
   ],
   "ISM_LineMagenta": [
    64,
    "c7a81c0e0b49"
   ],
   "ISM_LineYellow": [
    72,
    "4dd6cf19d805"
   ],
   "ISM_LineGreen": [
    104,
    "4c70d6b9ac38"
   ],
   "ISM_LineWhite": [
    1628,
    "140fefb7450d"
   ],
   "ISM_LineBorder": [
    312,
    "4132cff62ac6"
   ],
   "ISM_Ceiling": [
    0,
    "da39a3ee5e6b"
   ],
   "ISM_F_Locker_Closed": [
    522,
    "bc1e34e76d3e"
   ],
   "ISM_F_Locker_Open": [
    81,
    "629b121f83e8"
   ],
   "ISM_F_Server_Rack": [
    76,
    "39073316addf"
   ],
   "ISM_F_Desk": [
    28,
    "edb52f21f01f"
   ],
   "ISM_F_Chair": [
    28,
    "1c2dc5c5830d"
   ],
   "ISM_F_Chair_Fallen": [
    0,
    "da39a3ee5e6b"
   ],
   "ISM_F_Crate_Large": [
    2,
    "3f889d6afb96"
   ],
   "ISM_F_Crate_Small": [
    14,
    "af70ae6693a9"
   ],
   "ISM_F_Drum": [
    16,
    "633e935027c6"
   ],
   "ISM_F_Shelf": [
    174,
    "7833561b4af1"
   ],
   "ISM_F_Cart": [
    21,
    "b178cfeb7ae9"
   ],
   "ISM_F_Server_Rack_Leds": [
    76,
    "39073316addf"
   ],
   "ISM_F_Desk_Screen": [
    28,
    "edb52f21f01f"
   ]
  },
  "Spawned": {
   "BP_EscapeHatch_MapGen_C": [
    1,
    "77b98a403418"
   ],
   "BP_Cage_C": [
    1,
    "8ba7f07619f4"
   ],
   "BP_ExitDoor_C": [
    9,
    "0a66b4a829fa"
   ]
  }
 },
 "20261203": {
  "Grid": "566f752abcc4",
  "Vars": "6f55e72b8624",
  "ISM": {
   "ISM_BorderWall": [
    160,
    "6c348156285c"
   ],
   "ISM_RoomWall": [
    250,
    "e6f10d768607"
   ],
   "ISM_PathWall": [
    299,
    "4eaf1119ac3e"
   ],
   "ISM_RoomFloor": [
    393,
    "c4f9cde10b46"
   ],
   "ISM_PathFloor": [
    579,
    "479540f44467"
   ],
   "ISM_Door": [
    0,
    "da39a3ee5e6b"
   ],
   "ISM_LineCyan": [
    76,
    "16555c2a27de"
   ],
   "ISM_LineMagenta": [
    80,
    "bc50f551bffd"
   ],
   "ISM_LineYellow": [
    76,
    "d025e5476512"
   ],
   "ISM_LineGreen": [
    84,
    "0a3e4bed061f"
   ],
   "ISM_LineWhite": [
    1272,
    "edb175e2fa73"
   ],
   "ISM_LineBorder": [
    312,
    "4132cff62ac6"
   ],
   "ISM_Ceiling": [
    0,
    "da39a3ee5e6b"
   ],
   "ISM_F_Locker_Closed": [
    135,
    "38765907439c"
   ],
   "ISM_F_Locker_Open": [
    31,
    "a6f99c9eb5bf"
   ],
   "ISM_F_Server_Rack": [
    550,
    "a123aada7680"
   ],
   "ISM_F_Desk": [
    0,
    "da39a3ee5e6b"
   ],
   "ISM_F_Chair": [
    0,
    "da39a3ee5e6b"
   ],
   "ISM_F_Chair_Fallen": [
    0,
    "da39a3ee5e6b"
   ],
   "ISM_F_Crate_Large": [
    2,
    "5c349df80787"
   ],
   "ISM_F_Crate_Small": [
    9,
    "b10d3e480743"
   ],
   "ISM_F_Drum": [
    6,
    "778abd1a2f5e"
   ],
   "ISM_F_Shelf": [
    40,
    "87871e783c25"
   ],
   "ISM_F_Cart": [
    29,
    "59322facd970"
   ],
   "ISM_F_Server_Rack_Leds": [
    550,
    "a123aada7680"
   ],
   "ISM_F_Desk_Screen": [
    0,
    "da39a3ee5e6b"
   ]
  },
  "Spawned": {
   "BP_EscapeHatch_MapGen_C": [
    1,
    "49c79d125f5a"
   ],
   "BP_Cage_C": [
    1,
    "52711f50511c"
   ],
   "BP_ExitDoor_C": [
    9,
    "259e7368f8d8"
   ]
  }
 }
}


def log(s):
    unreal.log("[MapCheck] " + s)


def h(s):
    return hashlib.sha1(s.encode()).hexdigest()[:HASH_LEN]


def read_vars(act):
    res = {}
    for v in VAR_NAMES:
        try:
            x = act.get_editor_property(v)
            res[v] = list(x) if hasattr(x, "__len__") else x
        except Exception as e:
            res[v] = "ERR " + str(e)
    return res


def read_isms(act):
    res = {}
    for comp in act.get_components_by_class(unreal.InstancedStaticMeshComponent):
        rows = []
        for i in range(comp.get_instance_count()):
            t = comp.get_instance_transform(i, False)
            l, r, s = t.translation, t.rotation.rotator(), t.scale3d
            rows.append("%.1f,%.1f,%.1f|%.1f,%.1f,%.1f|%.3f,%.3f,%.3f" % (l.x, l.y, l.z, r.roll, r.pitch, r.yaw, s.x, s.y, s.z))
        rows.sort()
        res[comp.get_name()] = [len(rows), h("\n".join(rows))]
    return res


def read_spawned(act):
    """生成で置いたアクタ = BP_MapGenerator の子で、目印（SpawnTag）の付いた物。"""
    sp = {}
    tag = act.get_editor_property("SpawnTag")
    for a in act.get_attached_actors():
        if not a.actor_has_tag(tag):
            continue
        t = a.get_actor_transform()
        l, r, s = t.translation, t.rotation.rotator(), t.scale3d
        sp.setdefault(a.get_class().get_name(), []).append("%.1f,%.1f,%.1f|%.1f|%.3f,%.3f,%.3f" % (l.x, l.y, l.z, r.yaw, s.x, s.y, s.z))
    return {k: [len(v), h("\n".join(sorted(v)))] for k, v in sp.items()}


def main():
    sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    acts = [a for a in sub.get_all_level_actors() if a.get_class().get_name().startswith(BP_CLASS_PREFIX)]
    if len(acts) != 1:
        log("レベルに BP_MapGenerator を 1 つだけ置いてから実行してください（今は %d 個）" % len(acts))
        return
    act = acts[0]
    old_seed = act.get_editor_property("Seed")
    old_ceiling = act.get_editor_property("ShowCeiling")
    all_ok = True
    try:
        act.set_editor_property("ShowCeiling", CHECK_SHOW_CEILING)
        for seed, exp in sorted(EXPECT.items(), key=lambda kv: int(kv[0])):
            act.set_editor_property("Seed", int(seed))
            act.call_method("Generate")
            grid = h(",".join(map(str, act.get_editor_property("Grid"))))
            var = h(json.dumps(read_vars(act), sort_keys=True))
            ism = read_isms(act)
            spawned = read_spawned(act)
            diff = []
            if grid != exp["Grid"]:
                diff.append("マス目が違う")
            if var != exp["Vars"]:
                diff.append("置き場・部屋の変数が違う")
            for k in sorted(set(ism) | set(exp["ISM"])):
                if ism.get(k) != exp["ISM"].get(k):
                    diff.append("%s: 基準 %s → 今 %s" % (k, exp["ISM"].get(k), ism.get(k)))
            for k in sorted(set(spawned) | set(exp["Spawned"])):
                if spawned.get(k) != exp["Spawned"].get(k):
                    diff.append("置いた %s: 基準 %s → 今 %s" % (k, exp["Spawned"].get(k), spawned.get(k)))
            total = sum(c for c, _ in ism.values())
            placed = " ".join("%s×%d" % (k[:-2] if k.endswith("_C") else k, c) for k, (c, _) in sorted(spawned.items()))
            log("Seed %9s  インスタンス %5d  %s  %s" % (seed, total, placed, "同じ" if not diff else "違う: " + " / ".join(diff)))
            all_ok = all_ok and not diff
    finally:
        act.set_editor_property("Seed", old_seed)
        act.set_editor_property("ShowCeiling", old_ceiling)
        act.call_method("Generate")
    log("結果: " + ("6 シードとも基準と同じ（マップ生成は壊れていない）" if all_ok else "違いがある（上の行を Kaneko に見せてください）"))


main()
