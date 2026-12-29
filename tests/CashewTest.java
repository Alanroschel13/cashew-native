package dev.peanuts.app;
import java.util.*;
import dev.peanuts.update.Shown;

public final class CashewTest {
    public static void main(String[] args) {
        for (String id : Arrays.asList("010003F003A34000", "0100187003A36000", "0100ABF008968000",
                "01008DB008C2C000", "01001F5010DFA000", "0100A3D008C5C000", "01008F6008C5E000")) {
            Map<String,String> env = new HashMap<>();
            CashewProfile.defaults(env, id, false);
            assert env.isEmpty();
            CashewProfile.defaults(env, id, true);
            assert "3".equals(env.get("DM_VK_PSO_SLOTS"));
            boolean paldea = id.equals("0100A3D008C5C000") || id.equals("01008F6008C5E000");
            assert Objects.equals(env.get("DM_VK_NAN_FIX"), paldea ? null : "1");
            if (id.startsWith("010003") || id.startsWith("010018")) {
                assert "0".equals(env.get("DM_VK_CHUNK_PASS"));
                assert "40".equals(env.get("PN_LOCK_SPIN"));
                assert "1".equals(env.get("DM_CORE_PREEMPT"));
            } else assert env.size() == (id.equals("01001F5010DFA000") ? 3 : id.equals("0100ABF008968000") || id.equals("01008DB008C2C000") ? 19 : 4);
            boolean galar = id.equals("0100ABF008968000") || id.equals("01008DB008C2C000");
            assert Objects.equals(env.get("DM_NVN_CMD_SHADOW"), galar ? "1" : null) && Objects.equals(env.get("DM_VK_COPY_RUN"), galar ? "1" : null) && Objects.equals(env.get("DM_VK_LAYERED"), galar ? "1" : null);
            assert Objects.equals(env.get("DM_CASHEW_SCENE_MIN"), galar ? "50" : null);
            assert env.get("DM_VK_TEX_BULK") == null && Objects.equals(env.get("DM_VK_IMG_AHEAD"), galar ? "1" : null);
            assert Objects.equals(env.get("DM_VK_ADPF_GAME"), galar ? "75" : null) && Objects.equals(env.get("DM_CPU_GAME_STRONG"), galar ? "1" : null);
            assert Objects.equals(env.get("DM_CPU_UI_SMALL"), galar ? "1" : null) && Objects.equals(env.get("DM_CPU_GAME_NICE"), galar ? "-8" : null);
            assert Objects.equals(env.get("DM_VK_IMG_FAMILY"), galar ? "0" : null) && Objects.equals(env.get("DM_VK_IMG_STORAGE_LATE"), galar ? "1" : null) && Objects.equals(env.get("DM_VK_RP_AREA_MIN"), galar ? "500000" : null);
            assert Objects.equals(env.get("DM_UI_CPU"), galar ? "1" : null) && Objects.equals(env.get("DM_VK_DEPTH_PART"), galar ? "1" : null) && Objects.equals(env.get("DM_CASHEW_GYM_30"), galar ? "1" : null);
            assert Objects.equals(env.get("DM_VK_CHUNK_PASS"), galar ? "400" : id.startsWith("010003") || id.startsWith("010018") ? "0" : null);
            assert Objects.equals(env.get("DM_VK_TF_JOIN"), paldea || id.equals("01001F5010DFA000") ? "1" : null);   // a fix stays in the games whose logs showed the problem
            assert Objects.equals(env.get("DM_FPS_STEP_VSYNC"), paldea || galar ? "1" : null) && Objects.equals(env.get("DM_VK_SLOT_DEAD"), paldea ? "1" : null);
            env.replaceAll((k,v) -> "custom");
            CashewProfile.defaults(env, id, true);
            assert env.values().stream().allMatch("custom"::equals);
        }
        assert CashewProfile.scale("0100ABF008968000", true) == 3 && CashewProfile.scale("01008DB008C2C000", true) == 3;
        assert CashewProfile.scale("0100ABF008968000", false) == 0 && CashewProfile.scale("0100A3D008C5C000", true) == 0;
        assert CashewProfile.option("DM_CASHEW_NEAR_SPAWN") && CashewProfile.option("DM_CASHEW_LIGHT_SHADOWS") && CashewProfile.option("DM_CASHEW_SCENE_SCALE") && !CashewProfile.option("DM_VK_NO_OCCLUSION");
        assert CashewProfile.handheld("0100A3D008C5C000", true) && CashewProfile.handheld("01008F6008C5E000", true);
        assert !CashewProfile.handheld("0100A3D008C5C000", false) && !CashewProfile.handheld("01001F5010DFA000", true) && !CashewProfile.handheld("0100ABF008968000", true);
        assert !CashewProfile.supported(null) && !CashewProfile.supported("other");
        assert Shown.version("0.2.3.4").equals("0.2.3.4");
        assert Shown.patch("0.2.3.5","0.2.3.4");
        System.out.println("Cashew profiles and version tests passed");
    }
}
