package ro.cobrabm.fexdroid;

/** The UI exposes two selectors. Keep one atomic preset for warmup and gameplay. */
public final class Resolution2018 {
    private Resolution2018() {}
    public static String output(String raw) {
        if (raw == null) return "720p";
        switch (raw) {
            case "640x360": case "360p": return "360p";
            case "854x480": case "480p": return "480p";
            case "960x540": case "540p": return "540p";
            case "native": case "1080p": case "1920x1080":
            case "fsr1080p": case "fsr1080q": case "gsr1080q": case "gsr1080p": return "native";
            default: return "720p";
        }
    }
    public static String quality(String raw) {
        if ("gsr720u".equals(raw)) return "u";
        if ("gsr720q".equals(raw) || "gsr1080q".equals(raw) ||
            "fsr720q".equals(raw) || "fsr1080q".equals(raw)) return "q";
        if ("gsr720p".equals(raw) || "gsr1080p".equals(raw) ||
            "fsr720p".equals(raw) || "fsr1080p".equals(raw)) return "p";
        return "off";
    }
    public static String dimensions(String raw) {
        String out=output(raw),preset=quality(raw);
        boolean full="native".equals(out);
        String target=full?"1920×1080":"480p".equals(out)?"854×480":"540p".equals(out)?"960×540":"360p".equals(out)?"640×360":"1280×720";
        if ("off".equals(preset)) return target;
        String input="u".equals(preset)?"960×540":"q".equals(preset)?(full?"1280×720":"854×480"):(full?"960×540":"640×360");
        return input+" → "+target;
    }
    public static String[] modes(String output) {
        if ("720p".equals(output)) return new String[]{"off","u","q","p"};
        if ("native".equals(output)) return new String[]{"off","q","p"};
        return new String[]{"off"};
    }
    public static int presetIndex(String raw) {
        String[] choices=modes(output(raw));
        String selected=quality(raw);
        for (int i=0;i<choices.length;i++) if (choices[i].equals(selected)) return i;
        return 0;
    }
    public static int[] presets(String output) {
        if ("720p".equals(output)) return new int[]{com.gow3.android.R.string.param_option_off,
            com.gow3.android.R.string.gow_gsr720u,com.gow3.android.R.string.gow_gsr720q,com.gow3.android.R.string.gow_gsr720p};
        if ("native".equals(output)) return new int[]{com.gow3.android.R.string.param_option_off,
            com.gow3.android.R.string.gow_gsr1080q,com.gow3.android.R.string.gow_gsr1080p};
        return new int[]{com.gow3.android.R.string.param_option_off};
    }
    public static String encode(String output, String quality) {
        if ("u".equals(quality)) {
            if ("720p".equals(output)) return "gsr720u";
            quality="q";
        }
        if (!"q".equals(quality) && !"p".equals(quality)) return output;
        if ("720p".equals(output)) return "gsr720"+quality;
        if ("native".equals(output)) return "gsr1080"+quality;
        return output;
    }
}
