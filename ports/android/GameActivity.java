package io.github.pkroliszewski.a800rs;

import android.os.Bundle;
import android.view.*;
import android.widget.*;
import java.util.HashMap;
import org.libsdl.app.SDLActivity;

public class GameActivity extends SDLActivity {
    private static native void setControls(int mask);
    private static native void switchView();
    private int mask;
    private TouchPad stick,fire;
    private void change(int group,int value) {
        mask=(mask & ~group) | value;
        setControls(mask);
    }
    private void place(TouchPad pad,int side,int size,int gap) {
        RelativeLayout.LayoutParams params=new RelativeLayout.LayoutParams(size,size);
        params.addRule(side);
        params.addRule(RelativeLayout.ALIGN_PARENT_BOTTOM);
        params.setMargins(gap,0,gap,gap);
        pad.setLayoutParams(params);
    }
    @Override public void setOrientationBis(int w,int h,boolean resizable,String hint) {
        setRequestedOrientation(android.content.pm.ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE);
    }
    @Override public boolean dispatchKeyEvent(KeyEvent event) {
        if (event.getKeyCode()!=KeyEvent.KEYCODE_BACK) return super.dispatchKeyEvent(event);
        if (event.getAction()==KeyEvent.ACTION_UP) finish();
        return true;
    }
    @Override public void onBackPressed() { finish(); }
    @Override protected void onDestroy() {
        super.onDestroy();
        // Only this isolated :game process owns the emulator's global state.
        android.os.Process.killProcess(android.os.Process.myPid());
    }
    @Override protected String[] getArguments() {
        HashMap<String,String> env=(HashMap<String,String>)getIntent().getSerializableExtra("env");
        env.forEach(SDLActivity::nativeSetenv);
        return getIntent().getStringArrayExtra("args");
    }

    private void control(String text,int bit,int side,int vertical,int size) {
        int px=Math.round(size*getResources().getDisplayMetrics().density);
        Button button=new Button(this);
        button.setText(text);
        button.setAlpha(.65f);
        RelativeLayout.LayoutParams params=new RelativeLayout.LayoutParams(px,px);
        params.addRule(side);
        params.addRule(vertical);
        if (bit==-1) button.setOnClickListener(v -> finish());
        else if (bit==0) button.setOnClickListener(v -> switchView());
        else button.setOnTouchListener((v,e) -> {
            int action=e.getActionMasked();
            boolean down=action!=MotionEvent.ACTION_UP && action!=MotionEvent.ACTION_CANCEL;
            button.setPressed(down);
            change(bit,down?bit:0);
            return true;
        });
        mLayout.addView(button,params);
    }
    @Override protected void onCreate(Bundle state) {
        super.onCreate(state);
        if (mLayout==null) return;
        mLayout.setMotionEventSplittingEnabled(true);
        stick=new TouchPad(this,false,value -> change(15,value));
        fire=new TouchPad(this,true,value -> change(16,value));
        mLayout.addView(stick,1,1);
        mLayout.addView(fire,1,1);
        mLayout.addOnLayoutChangeListener((v,l,t,r,b,ol,ot,or,ob) -> {
            int h=b-t, w=r-l;
            if (h<=0 || w<=0 || (h==ob-ot && w==or-ol)) return;
            place(stick,RelativeLayout.ALIGN_PARENT_LEFT,Math.min(w*30/100,h*52/100),h/30);
            place(fire,RelativeLayout.ALIGN_PARENT_RIGHT,Math.min(w/5,h/3),h/22);
        });
        control("Exit",-1,RelativeLayout.ALIGN_PARENT_RIGHT,RelativeLayout.CENTER_VERTICAL,68);
        control("Start",32,RelativeLayout.ALIGN_PARENT_RIGHT,RelativeLayout.ALIGN_PARENT_TOP,76);
        control("View",0,RelativeLayout.ALIGN_PARENT_LEFT,RelativeLayout.ALIGN_PARENT_TOP,76);
    }
    @Override protected void onPause() {
        if (stick!=null) stick.reset();
        if (fire!=null) fire.reset();
        mask=0;
        if (mLayout!=null) setControls(0);
        super.onPause();
    }
}
