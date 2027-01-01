package io.github.pkroliszewski.a800rs;

import java.io.*;
import java.util.*;
import java.security.MessageDigest;
import org.json.*;

final class Pack {
    static final int LIMIT = 128 << 20;
    final String title, artworkTitle, hash, id, details;
    final File file;
    final Map<String,String> env = new HashMap<>();
    final ArrayList<String> args = new ArrayList<>();

    static void require(boolean valid) throws IOException {
        if (!valid) throw new IOException("Invalid or damaged A8RS package");
    }

    static String transfer(InputStream in, File out, long count) throws Exception {
        MessageDigest sha = MessageDigest.getInstance("SHA-256");
        try (OutputStream dst = out == null ? null : new FileOutputStream(out)) {
            byte[] buf = new byte[65536];
            while (count > 0) {
                int n = in.read(buf, 0, (int)Math.min(count,buf.length));
                if (n < 0) break;
                if (dst != null) dst.write(buf,0,n);
                sha.update(buf,0,n);
                count -= n;
            }
        }
        StringBuilder text = new StringBuilder();
        for (byte b : sha.digest()) text.append(String.format(Locale.ROOT,"%02x",b));
        return text.toString();
    }

    static String digest(File file) throws Exception {
        try (InputStream in = new FileInputStream(file)) {
            return transfer(in,null,file.length());
        }
    }

    private static String notes(JSONObject data) throws JSONException {
        if (data==null) return "No credits supplied with this package.";
        StringBuilder text=new StringBuilder();
        if (data.has("author")) text.append("Package by ").append(data.getString("author")).append("\n");
        if (data.has("version")) text.append("Package version ").append(data.getString("version")).append("\n");
        if (data.has("originalGame")) {
            JSONObject game=data.getJSONObject("originalGame");
            text.append("\nOriginal game\n").append(game.optString("title"));
            for (String key:new String[]{"publisher","year"})
                if (game.has(key)) text.append(" · ").append(game.getString(key));
        }
        if (data.has("credits")) {
            JSONArray credits=data.getJSONArray("credits");
            for (int i=0;i<credits.length();i++) text.append("\n\n").append(credits.getString(i));
        }
        text.append("\n\nArtwork license\n").append(data.optString("artworkLicense","No separate terms specified in this package."));
        if (data.has("homepage")) text.append("\n\n").append(data.getString("homepage"));
        return text.toString();
    }

    Pack(File source, File dir) throws Exception {
        file = source;
        try (DataInputStream in = new DataInputStream(new BufferedInputStream(new FileInputStream(source)))) {
            require(source.length() <= LIMIT && in.readLong() == 0x4138525301000000L);
            int length = Integer.reverseBytes(in.readInt());
            require(length > 0 && length <= 16384);
            byte[] header = new byte[length];
            in.readFully(header);
            JSONObject m = new JSONObject(new String(header,"UTF-8"));
            id = m.getString("id");
            title = m.getString("title");
            hash = m.getString("sha256");
            JSONObject metadata = m.has("metadata") ? m.getJSONObject("metadata") : null;
            JSONObject original = metadata == null ? null : metadata.optJSONObject("originalGame");
            String name = original == null ? "" : original.optString("title", "").trim();
            artworkTitle = "Artwork for " + (name.isEmpty() ? title : name);
            details = "You must provide your own ROM. No game ROM is included.\n\n" + notes(metadata)
                +"\n\nRenderer · "+m.getString("renderer")+"\nCartridge SHA-256\n"+hash;
            require(m.length()==(m.has("metadata")?8:7) && id.matches("[a-z0-9][a-z0-9._-]{0,63}") &&
                hash.matches("[a-f0-9]{64}") && !title.trim().isEmpty() && title.length()<=192);
            int type = m.getInt("cartType");
            require(m.get("cartType") instanceof Integer && type>=1 && type<=255);
            Collections.addAll(args,"-cart-type",String.valueOf(type));
            boolean scene = m.getString("renderer").equals("scene4");
            require(scene || m.getString("renderer").equals("bands4"));
            JSONArray gains = m.getJSONArray("gains");
            require(gains.length()==(scene?0:2));
            for (int i=0;i<gains.length();i++) {
                int gain = gains.getInt(i);
                require(gains.get(i) instanceof Integer && gain>=0 && gain<=256);
                env.put("ARS_GAIN_"+(i==0?"A":"B"),String.valueOf(gain));
            }
            List<String> slots = new ArrayList<>(Arrays.asList((scene?"SCENE":
                "PLAN FIELD STYLE POSES PATTERNS ATLAS TEXTURE BARRIER SECONDARY GALLERY DEEP").split(" ")));
            JSONArray files = m.getJSONArray("files");
            if (files.length()==slots.size()+1) slots.add("VIEW");
            require(files.length()==slots.size());
            long remaining = source.length()-12-length;
            for (int i=0;i<slots.size();i++) {
                JSONObject f = files.getJSONObject(i);
                String slot = slots.get(i);
                int n = f.getInt("size");
                require(f.length()==3 && f.get("size") instanceof Integer && slot.equals(f.getString("slot"))
                    && n>0 && n<=remaining && f.getString("sha256").matches("[a-f0-9]{64}"));
                remaining -= n;
                if (dir != null) {
                    File dest = new File(dir,slot);
                    require(transfer(in,dest,n).equals(f.getString("sha256")) && dest.length()==n);
                    env.put("ARS_"+slot,dest.getPath());
                }
            }
            require(remaining==0);
        }
    }

    String[] launch(File rom, File home) throws Exception {
        require(hash.equals(digest(rom)));
        String path = rom.getPath();
        env.put("ARS_STUDIO_PROFILE","1");
        env.put("HOME",home.getPath());
        if (env.containsKey("ARS_SCENE")) env.put("ARS_CART",path);
        else Collections.addAll(args,"-antic2-art",env.get("ARS_FIELD"),env.get("ARS_TEXTURE"),path,
            "-antic2-mine",env.get("ARS_BARRIER"),env.get("ARS_ATLAS"),"-antic2-gallery",env.get("ARS_GALLERY"),
            "-antic2-deep",env.get("ARS_DEEP"),"-antic2-miner",env.get("ARS_SECONDARY"),
            "-antic2-pack",env.get("ARS_PATTERNS"),path);
        Collections.addAll(args,"-config",new File(home,"atari800.cfg").getPath(),"-fullscreen","-xl",
            "-antic2","-antic2-scale","4","-horiz-area","336","-vert-area","240","-cart",path,
            "-xl-rev","altirra","-basic-rev","altirra","-pal");
        return args.toArray(new String[0]);
    }
}
