package com.johnthesmallkid.mkaendurance;

import java.io.IOException;
import java.io.InputStream;
import java.util.Locale;
import org.json.JSONException;
import org.json.JSONObject;

final class Texts {
    static final String[] CODES = { "en", "es", "de", "fr", "it", "pt" };
    private static JSONObject all;
    static int language;

    static void load(InputStream file) throws IOException, JSONException {
        if (all != null) return;
        java.io.ByteArrayOutputStream bytes = new java.io.ByteArrayOutputStream();
        byte[] part = new byte[8192];
        for (int n; (n = file.read(part)) > 0; ) bytes.write(part, 0, n);
        all = new JSONObject(bytes.toString("UTF-8"));
        for (int i = 0; i < CODES.length; i++)
            if (Locale.getDefault().getLanguage().equals(CODES[i])) language = i;
    }

    static String of(int language, String key) {
        return all.optJSONObject(CODES[language]).optString(key);
    }

    static String get(String key, Object... names) {
        return String.format(Locale.ROOT, of(language, key), names);
    }
}
