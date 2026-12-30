package com.johnthesmallkid.mkaendurance;

import android.app.Activity;
import android.content.Intent;
import android.graphics.Color;
import android.net.Uri;
import android.os.Bundle;
import android.os.ParcelFileDescriptor;
import android.provider.DocumentsContract;
import android.view.Gravity;
import android.view.WindowManager;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ProgressBar;
import android.widget.TextView;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;

public class MainActivity extends Activity {
    private static final int PICK_ORIGINAL = 1, PICK_NEW = 2;
    private static final String NEW_NAME = "SLUS_214.10.MKA Endurance V1.7.iso";

    private static boolean working;
    private Uri original;
    private Button start;
    private ProgressBar bar;
    private TextView status;
    private int shown = -1;

    @Override protected void onCreate(Bundle saved) {
        super.onCreate(saved);
        LinearLayout page = new LinearLayout(this);
        page.setOrientation(LinearLayout.VERTICAL);
        page.setGravity(Gravity.CENTER);
        page.setPadding(48, 48, 48, 48);
        page.setBackgroundColor(Color.BLACK);
        text(page, 24).setText("MKA Endurance Repacker");
        text(page, 15).setText("You need your own unmodified copy of Mortal Kombat: Armageddon (PS2, NTSC-U) as an .iso, "
                               + "and about 5 GB free. Your original is never changed.");
        start = new Button(this);
        start.setText("Pick your ISO");
        start.setOnClickListener(view -> pickOriginal());
        page.addView(start);
        bar = new ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal);
        bar.setMax(1000);
        page.addView(bar, new LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT));
        status = text(page, 15);
        setContentView(page);
        if (saved != null && saved.getString("original") != null) original = Uri.parse(saved.getString("original"));
    }

    @Override protected void onSaveInstanceState(Bundle state) {
        super.onSaveInstanceState(state);
        if (original != null) state.putString("original", original.toString());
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
            status.setText("Pick a different file to save to, the original stays as it is.");
            return;
        }
        working = true;
        start.setEnabled(false);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        new Thread(() -> {
            String said;
            try (ParcelFileDescriptor in = getContentResolver().openFileDescriptor(from, "r");
                 ParcelFileDescriptor out = getContentResolver().openFileDescriptor(to, "rw");
                 FileInputStream source = new FileInputStream(in.getFileDescriptor());
                 FileInputStream back = new FileInputStream(out.getFileDescriptor());
                 FileOutputStream target = new FileOutputStream(out.getFileDescriptor())) {
                new Repacker(source.getChannel(), back.getChannel(), target.getChannel(),
                             () -> getAssets().open("MKA_Endurance.patch"), this::show).run();
                said = "All done! Your new ISO is ready.";
            } catch (IOException | RuntimeException | OutOfMemoryError error) {
                try {
                    DocumentsContract.deleteDocument(getContentResolver(), to);
                } catch (Exception ignored) {
                }
                said = "Stopped. " + (error.getMessage() == null ? error.toString() : error.getMessage());
            }
            String last = said;
            runOnUiThread(() -> {
                working = false;
                getWindow().clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
                start.setEnabled(true);
                status.setText(last);
            });
        }).start();
    }

    private void show(String what, long done, long total) {
        int now = (int) (1000 * done / Math.max(total, 1));
        if (now == shown) return;
        shown = now;
        runOnUiThread(() -> {
            bar.setProgress(now);
            status.setText(what + "...\nKeep this open until it's done.");
        });
    }
}
