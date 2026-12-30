package com.johnthesmallkid.mkaendurance;

import android.app.Activity;
import android.content.Intent;
import android.graphics.Color;
import android.net.Uri;
import android.os.Bundle;
import android.os.ParcelFileDescriptor;
import android.provider.DocumentsContract;
import android.view.Gravity;
import android.view.View;
import android.view.WindowManager;
import android.widget.AdapterView;
import android.widget.ArrayAdapter;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ProgressBar;
import android.widget.Spinner;
import android.widget.TextView;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import org.json.JSONException;

public class MainActivity extends Activity {
    private static final int PICK_ORIGINAL = 1, PICK_NEW = 2;
    private static final String NEW_NAME = "SLUS_214.10.MKA Endurance V1.7.iso";

    private static boolean working;
    private Uri original;
    private Button start;
    private ProgressBar bar;
    private TextView need, status;
    private String said = "", saidName = "";
    private int shown = -1;

    @Override protected void onCreate(Bundle saved) {
        super.onCreate(saved);
        try (InputStream file = getAssets().open("texts.json")) {
            Texts.load(file);
        } catch (IOException | JSONException error) {
            throw new IllegalStateException(error);
        }
        LinearLayout page = new LinearLayout(this);
        page.setOrientation(LinearLayout.VERTICAL);
        page.setGravity(Gravity.CENTER);
        page.setPadding(48, 48, 48, 48);
        page.setBackgroundColor(Color.BLACK);
        text(page, 24).setText("MKA Endurance Repacker");
        page.addView(languages(), new LinearLayout.LayoutParams(LinearLayout.LayoutParams.WRAP_CONTENT, LinearLayout.LayoutParams.WRAP_CONTENT));
        need = text(page, 15);
        start = new Button(this);
        start.setOnClickListener(view -> pickOriginal());
        page.addView(start);
        bar = new ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal);
        bar.setMax(1000);
        page.addView(bar, new LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT));
        status = text(page, 15);
        setContentView(page);
        translate();
        if (saved != null && saved.getString("original") != null) original = Uri.parse(saved.getString("original"));
    }

    @Override protected void onSaveInstanceState(Bundle state) {
        super.onSaveInstanceState(state);
        if (original != null) state.putString("original", original.toString());
    }

    private Spinner languages() {
        String[] names = new String[Texts.CODES.length];
        for (int i = 0; i < names.length; i++) names[i] = Texts.of(i, "language");
        ArrayAdapter<String> list = new ArrayAdapter<>(this, android.R.layout.simple_spinner_item, names);
        list.setDropDownViewResource(android.R.layout.simple_spinner_dropdown_item);
        Spinner spinner = new Spinner(this);
        spinner.setAdapter(list);
        spinner.setSelection(Texts.language);
        spinner.setOnItemSelectedListener(new AdapterView.OnItemSelectedListener() {
            @Override public void onItemSelected(AdapterView<?> parent, View view, int which, long id) {
                Texts.language = which;
                translate();
            }
            @Override public void onNothingSelected(AdapterView<?> parent) { }
        });
        return spinner;
    }

    private void translate() {
        need.setText(Texts.get("you_need"));
        start.setText(Texts.get("pick_iso"));
        if (!said.isEmpty()) say(said, saidName);
    }

    private void say(String key, String name) {
        said = key;
        saidName = name;
        status.setText(Texts.get(key, name) + (working ? "...\n" + Texts.get("keep_open") : ""));
    }

    private TextView text(LinearLayout page, int size) {
        TextView view = new TextView(this);
        view.setTextSize(size);
        view.setTextColor(Color.WHITE);
        view.setGravity(Gravity.CENTER);
        view.setPadding(0, 24, 0, 24);
        page.addView(view);
        return view;
    }

    private void pickOriginal() {
        if (working) return;
        Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT);
        intent.addCategory(Intent.CATEGORY_OPENABLE);
        intent.setType("*/*");
        startActivityForResult(intent, PICK_ORIGINAL);
    }

    @Override protected void onActivityResult(int request, int result, Intent data) {
        if (result != RESULT_OK || data == null || data.getData() == null) return;
        if (request == PICK_ORIGINAL) {
            original = data.getData();
            Intent intent = new Intent(Intent.ACTION_CREATE_DOCUMENT);
            intent.addCategory(Intent.CATEGORY_OPENABLE);
            intent.setType("application/octet-stream");
            intent.putExtra(Intent.EXTRA_TITLE, NEW_NAME);
            startActivityForResult(intent, PICK_NEW);
        } else if (request == PICK_NEW && original != null && !working) {
            begin(original, data.getData());
        }
    }

    private void begin(Uri from, Uri to) {
        if (from.equals(to)) {
            say("same_file", "");
            return;
        }
        working = true;
        start.setEnabled(false);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        new Thread(() -> {
            String problem = null;
            try (ParcelFileDescriptor in = getContentResolver().openFileDescriptor(from, "r");
                 ParcelFileDescriptor out = getContentResolver().openFileDescriptor(to, "rw");
                 FileInputStream source = new FileInputStream(in.getFileDescriptor());
                 FileInputStream back = new FileInputStream(out.getFileDescriptor());
                 FileOutputStream target = new FileOutputStream(out.getFileDescriptor())) {
                new Repacker(source.getChannel(), back.getChannel(), target.getChannel(),
                             () -> getAssets().open("MKA_Endurance.patch"), this::show).run();
            } catch (IOException | RuntimeException | OutOfMemoryError error) {
                try {
                    DocumentsContract.deleteDocument(getContentResolver(), to);
                } catch (Exception ignored) {
                }
                problem = Texts.get("stopped") + " " + (error.getMessage() == null ? error.toString() : error.getMessage());
            }
            String last = problem;
            runOnUiThread(() -> {
                working = false;
                getWindow().clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
                start.setEnabled(true);
                if (last == null) {
                    say("all_done", "");
                } else {
                    said = "";
                    status.setText(last);
                }
            });
        }).start();
    }

    private void show(String what, String name, long done, long total) {
        int now = (int) (1000 * done / Math.max(total, 1));
        if (now == shown) return;
        shown = now;
        runOnUiThread(() -> {
            bar.setProgress(now);
            say(what, name);
        });
    }
}
