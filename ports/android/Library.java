package io.github.pkroliszewski.a800rs;

import android.app.*;
import android.content.*;
import android.os.*;
import android.net.Uri;
import android.provider.DocumentsContract;
import android.provider.DocumentsContract.Document;
import android.database.Cursor;
import android.view.*;
import android.widget.*;
import java.util.*;
import java.io.*;
import java.net.*;
import org.json.JSONObject;

public class Library extends Activity {
    private final Set<String> bundled = new HashSet<>();
    private final List<Pack> games = new ArrayList<>();
    private LinearLayout panel;
    private TextView status;
    private boolean busy;
    private String version;
    private Information information;

    private Button button(String text, View.OnClickListener action) {
        Button b = new Button(this);
        b.setText(text);
        b.setAllCaps(false);
        b.setOnClickListener(v -> { if (!busy) action.onClick(v); });
        panel.addView(b);
        return b;
    }

    protected void onCreate(Bundle state) {
        super.onCreate(state);
        ScrollView root = new ScrollView(this);
        panel = new LinearLayout(this);
        panel.setOrientation(LinearLayout.VERTICAL);
        panel.setPadding(48,100,48,100);
        root.setBackgroundColor(0xff101d2a);
        root.addView(panel);
        setContentView(root);
        try {
            information = new Information(this);
            version = getPackageManager().getPackageInfo(getPackageName(),0).versionName;
            for (String name : getAssets().list("")) {
                if (!name.endsWith(".a8rs") && !name.equals("logo.png")) continue;
                if (name.endsWith(".a8rs")) bundled.add(name);
                File dest = new File(getFilesDir(),name);
                try (InputStream in = getAssets().open(name)) {
                    Pack.transfer(in,dest,Pack.LIMIT);
                }
            }
            render("Choose a cartridge or scan a local folder.");
        } catch (Exception e) { Toast.makeText(this,e.toString(),Toast.LENGTH_LONG).show(); }
    }

    private File rom(Pack game) { return new File(getFilesDir(),game.hash+".rom"); }

    private boolean imported(Pack game) {
        return game.file.equals(new File(getFilesDir(),"external-"+game.id+".a8rs"));
    }

    private void confirmRemoval(Pack game) {
        if (busy || !imported(game)) return;
        new AlertDialog.Builder(this)
            .setTitle("Remove imported copy of “"+game.artworkTitle+"”?")
            .setMessage("Only the imported package in this app will be removed. Your ROM, original download and any built-in copy will stay in place.")
            .setNegativeButton("Cancel",null)
            .setPositiveButton("Remove",(dialog,which) -> {
                if (busy || !imported(game)) return;
                render(game.file.delete() ? "Removed imported copy of "+game.artworkTitle : "Could not remove package.");
            }).show();
    }

    private void render(String message) {
        panel.removeAllViews();
        ImageView logo = new ImageView(this);
        logo.setAdjustViewBounds(true);
        logo.setImageBitmap(android.graphics.BitmapFactory.decodeFile(new File(getFilesDir(),"logo.png").getPath()));
        panel.addView(logo);
        status = new TextView(this);
        status.setText("A800 RS  "+version+"   /   "+message);
        status.setPadding(0,32,0,32);
        panel.addView(status);
        TextView requirement = new TextView(this);
        requirement.setText("You must provide your own ROM.");
        panel.addView(requirement);
        games.clear();
        for (File file : getFilesDir().listFiles()) {
            // A previous APK may have unpacked packages no longer shipped.
            String name = file.getName();
            if (!name.endsWith(".a8rs") || (!bundled.contains(name) && !name.startsWith("external-"))) continue;
            try {
                Pack game = new Pack(file,null);
                games.add(game);
                TextView source = new TextView(this);
                String origin = imported(game) ? "Imported" : "Built-in";
                source.setText(game.artworkTitle.equals("Artwork for " + game.title) ? origin : origin + " · " + game.title);
                source.setTextColor(0xff63e2d4);
                source.setPadding(12,20,0,0);
                panel.addView(source);
                boolean ready = rom(game).isFile();
                Button play = button(game.artworkTitle+(ready?"   ·   Play":"   ·   Select ROM"),v -> {
                    if (ready) work(() -> {
                        Pack p = new Pack(file,getCacheDir());
                        Intent i = new Intent(this,GameActivity.class);
                        i.putExtra("args",p.launch(rom(p),getFilesDir()));
                        p.env.put("ARS_LOGO",new File(getFilesDir(),"logo.png").getPath());
                        i.putExtra("env",new HashMap<>(p.env));
                        runOnUiThread(() -> startActivity(i));
                        return "Ready";
                    });
                    else choose();
                });
                panel.removeView(play);
                LinearLayout row = new LinearLayout(this);
                row.addView(play,new LinearLayout.LayoutParams(0,-2,1));
                Button details = new Button(this);
                details.setText("Info");
                details.setAllCaps(false);
                details.setContentDescription("Info · "+game.artworkTitle);
                details.setOnClickListener(v -> information.page(game.artworkTitle,game.details,null,null));
                row.addView(details);
                if (imported(game)) {
                    ImageButton remove = new ImageButton(this);
                    remove.setImageResource(android.R.drawable.ic_menu_delete);
                    remove.setContentDescription("Remove imported copy of "+game.artworkTitle);
                    remove.setOnClickListener(v -> confirmRemoval(game));
                    row.addView(remove,new LinearLayout.LayoutParams(-2,-1));
                }
                panel.addView(row);
            } catch (Exception e) { status.setText(e.getMessage()); }
        }
        button("Scan ROM folder",v -> startActivityForResult(new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE),2));
        button("Import ROM or trusted .a8rs",v -> choose());
        button("Studio menu",v -> information.show(() -> work(this::updates)));
        button("GitHub releases ↗",v -> {
            Intent i = new Intent(Intent.ACTION_VIEW,Uri.parse("https://github.com/pkroliszewski/a800-remake-studio/releases"));
            try { startActivity(i); } catch (ActivityNotFoundException e) { status.setText("No browser installed"); }
        });
    }

    interface Job { String run() throws Exception; }
    private void work(Job job) {
        busy=true;
        status.setText("Working…");
        new Thread(() -> {
            String result;
            try { result=job.run(); }
            catch (Exception e) { result="Could not complete request. "+e.getMessage(); }
            String message=result;
            runOnUiThread(() -> { busy=false; if (!isDestroyed()) render(message); });
        }).start();
    }

    private void choose() {
        startActivityForResult(new Intent(Intent.ACTION_OPEN_DOCUMENT).setType("*/*")
            .addCategory(Intent.CATEGORY_OPENABLE),1);
    }

    protected void onActivityResult(int request,int result,Intent data) {
        super.onActivityResult(request,result,data);
        if (result!=RESULT_OK || data==null || data.getData()==null) return;
        Uri uri=data.getData();
        work(() -> {
            if (request==1) {
                try { return load(uri,true)?"Imported":"No compatible cartridge"; }
                catch (BuiltIn duplicate) { return duplicate.getMessage(); }
            }
            int n=scan(uri,DocumentsContract.getTreeDocumentId(uri),new HashSet<>());
            return n+" matching cartridge(s)";
        });
    }

    private int scan(Uri root,String id,Set<String> visited) throws Exception {
        if (!visited.add(id)) return 0;
        int n=0;
        Uri listing=DocumentsContract.buildChildDocumentsUriUsingTree(root,id);
        String[] fields={Document.COLUMN_DOCUMENT_ID,Document.COLUMN_MIME_TYPE,Document.COLUMN_SIZE};
        try (Cursor rows=getContentResolver().query(listing,fields,null,null,null)) {
            while (rows!=null && rows.moveToNext()) {
                String child=rows.getString(0);
                if (Document.MIME_TYPE_DIR.equals(rows.getString(1))) n+=scan(root,child,visited);
                else if (rows.getLong(2)<=33554432 && load(DocumentsContract.buildDocumentUriUsingTree(root,child),false)) n++;
            }
        }
        return n;
    }

    private static final class BuiltIn extends Exception {
        BuiltIn(String title) { super(title+" is already built in."); }
    }

    private boolean load(Uri uri,boolean allowPackage) throws Exception {
        File tmp=File.createTempFile("import",".tmp",getFilesDir());
        try (InputStream in=getContentResolver().openInputStream(uri)) {
            int max=allowPackage?Pack.LIMIT:33554432;
            String hash=Pack.transfer(in,tmp,max+1);
            if (tmp.length()>max) return false;
            for (Pack game:games) if (game.hash.equals(hash)) return tmp.renameTo(rom(game));
            if (allowPackage && tmp.length()>=12) {
                try (DataInputStream header=new DataInputStream(new FileInputStream(tmp))) {
                    if (header.readLong()!=0x4138525301000000L) return false;
                }
                for (Pack game:games)
                    if (!imported(game) && game.file.length()==tmp.length() && hash.equals(Pack.digest(game.file)))
                        throw new BuiltIn(game.artworkTitle);
                Pack p=new Pack(tmp,getCacheDir());
                return tmp.renameTo(new File(getFilesDir(),"external-"+p.id+".a8rs"));
            }
            return false;
        } finally { tmp.delete(); }
    }

    private String updates() throws Exception {
        HttpURLConnection c=(HttpURLConnection)new URL("https://api.github.com/repos/pkroliszewski/a800-remake-studio/releases/latest").openConnection();
        c.setConnectTimeout(8000);
        c.setReadTimeout(8000);
        try {
            if (c.getResponseCode()==404) return "No public release available";
            try (Scanner s=new Scanner(c.getInputStream(),"UTF-8")) {
                String tag=new JSONObject(s.useDelimiter("\\A").next()).getString("tag_name").replaceFirst("^v","");
                if (!tag.matches("[0-9]+[.][0-9]+[.][0-9]+")) return "Unknown release format";
                for (int i=0;i<3;i++) {
                    int diff=Integer.compare(Integer.parseInt(tag.split("[.]")[i]),Integer.parseInt(version.split("[.]")[i]));
                    if (diff!=0) return diff>0?"Update available · "+tag:"Up to date";
                }
                return "Up to date";
            }
        } finally { c.disconnect(); }
    }
}
