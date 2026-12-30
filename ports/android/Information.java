package io.github.pkroliszewski.a800rs;

import android.app.*;
import android.content.*;
import android.net.Uri;
import android.view.*;
import android.widget.*;
import java.io.*;
import java.util.Scanner;
import org.json.*;

final class Information {
    private final Activity owner;
    private final JSONObject info;

    Information(Activity owner) throws Exception {
        this.owner = owner;
        info = new JSONObject(read("StudioInfo.json"));
    }

    private String read(String name) throws IOException {
        try (Scanner scanner = new Scanner(owner.getAssets().open(name), "UTF-8")) {
            return scanner.useDelimiter("\\A").next();
        }
    }

    private void browse(String url) {
        try {
            owner.startActivity(new Intent(Intent.ACTION_VIEW, Uri.parse(url)));
        } catch (ActivityNotFoundException e) {
            Toast.makeText(owner, "No browser installed", Toast.LENGTH_SHORT).show();
        }
    }

    void page(String title, String body, String link, String label) {
        TextView text = new TextView(owner);
        int pad = Math.round(20 * owner.getResources().getDisplayMetrics().density);
        text.setPadding(pad,pad,pad,pad);
        text.setTextSize(15);
        text.setLineSpacing(0,1.15f);
        text.setTextColor(0xfff1f5fa);
        text.setTextIsSelectable(true);
        text.setText(body);
        ScrollView scroll = new ScrollView(owner);
        scroll.addView(text);
        AlertDialog.Builder dialog = new AlertDialog.Builder(owner)
            .setTitle(title).setView(scroll).setPositiveButton("Done",null);
        if (link!=null) dialog.setNeutralButton(label,(d,i) -> browse(link));
        dialog.show();
    }

    private void licenses() {
        JSONArray entries = info.optJSONArray("components");
        String[] names = new String[entries.length()+1];
        for (int i=0;i<entries.length();i++) names[i]=entries.optJSONObject(i).optString("title");
        names[entries.length()]="Game artwork";
        new AlertDialog.Builder(owner).setTitle("Licenses & Third-Party Notices")
            .setItems(names,(d,i) -> {
                try {
                    String body = i==entries.length() ? info.optString("artwork") :
                        read(entries.optJSONObject(i).optString("file"));
                    page(names[i],body,null,null);
                } catch (IOException e) {
                    Toast.makeText(owner,"Cannot read "+names[i],Toast.LENGTH_LONG).show();
                }
            }).setNegativeButton("Close",null).show();
    }

    void show(Runnable updates) {
        String[] items = {"About A800 Remake Studio", "Check for updates",
            "Licenses & Third-Party Notices", "Credits", "Visit GitHub ↗",
            "♥ Support Development", "Quit A800 Remake Studio"};
        new AlertDialog.Builder(owner).setTitle("A800 Remake Studio").setItems(items,(d,i) -> {
            switch (i) {
                case 0:
                    page(items[i],info.optString("motto")+"\n\nVersion "+info.optString("version")+
                        " · Build "+info.optInt("build")+"\nCreated by "+info.optString("author")+
                        "\n\n"+info.optString("about")+"\n\nSource archive · "+info.optString("source"),
                        info.optString("repo"),"Visit GitHub");
                    break;
                case 1: updates.run(); break;
                case 2: licenses(); break;
                case 3: page(items[i],info.optString("credits"),info.optString("hall"),"Sponsors Hall of Fame"); break;
                case 4: browse(info.optString("repo")); break;
                case 5: browse(info.optString("support")); break;
                case 6: owner.finish(); break;
            }
        }).setNegativeButton("Close",null).show();
    }
}
