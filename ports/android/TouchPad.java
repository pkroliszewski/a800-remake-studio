package io.github.pkroliszewski.a800rs;

import android.content.Context;
import android.graphics.*;
import android.view.*;
import java.util.function.IntConsumer;

/** Independent pointer capture lets one thumb steer while the other fires. */
final class TouchPad extends View {
    private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Path arrow = new Path();
    private final boolean fire;
    private final IntConsumer send;
    private int pointer = -1, bits;
    private float dx,dy;

    TouchPad(Context context,boolean fire,IntConsumer send) {
        super(context);
        this.fire=fire;
        this.send=send;
        setContentDescription(fire?"Fire":"Joystick");
        paint.setTextAlign(Paint.Align.CENTER);
        paint.setTypeface(Typeface.DEFAULT_BOLD);
        paint.setStrokeCap(Paint.Cap.ROUND);
        paint.setStrokeJoin(Paint.Join.ROUND);
    }

    private void update(int next) {
        if (next!=bits) {
            bits=next;
            send.accept(bits);
        }
        invalidate();
    }

    void reset() {
        pointer=-1;
        dx=dy=0;
        update(0);
    }

    @Override public boolean onTouchEvent(MotionEvent event) {
        int action=event.getActionMasked();
        if (action==MotionEvent.ACTION_DOWN) {
            float x=event.getX()-getWidth()/2f, y=event.getY()-getHeight()/2f;
            if (Math.hypot(x,y)>getWidth()/2f) return false;
            pointer=event.getPointerId(0);
        }
        int index=event.findPointerIndex(pointer);
        if (action==MotionEvent.ACTION_CANCEL || action==MotionEvent.ACTION_UP || index<0 ||
            (action==MotionEvent.ACTION_POINTER_UP && event.getActionIndex()==index)) {
            reset();
        } else if (fire) {
            update(16);
        } else {
            float radius=getWidth()/2f;
            float x=event.getX(index)/radius-1, y=event.getY(index)/radius-1;
            float length=(float)Math.hypot(x,y);
            float scale=Math.min(1,.53f/Math.max(.001f,length));
            dx=x*scale;
            dy=y*scale;
            // Small neutral zone and wider cardinal sectors for ladders and jumps.
            int next=0;
            if (length>(bits==0?.17f:.12f)) {
                if (Math.abs(x)>.46f*Math.abs(y)) next|=x<0?4:8;
                if (Math.abs(y)>.46f*Math.abs(x)) next|=y<0?1:2;
            }
            update(next);
        }
        return true;
    }

    private void disc(Canvas c,float r,int fill,int edge,float stroke) {
        paint.setStyle(Paint.Style.FILL);
        paint.setColor(fill);
        c.drawCircle(0,0,r,paint);
        paint.setStyle(Paint.Style.STROKE);
        paint.setStrokeWidth(stroke);
        paint.setColor(edge);
        c.drawCircle(0,0,r,paint);
    }

    @Override protected void onDraw(Canvas c) {
        float r=getWidth()/2f;
        c.translate(r,r);
        boolean active=bits!=0;
        if (fire) {
            disc(c,.96f*r,active?0x9cff6334:0x36ff6439,active?0xffffda91:0xafffa069,.026f*r);
            disc(c,.83f*r,active?0x45ffb841:0x17ff7034,0x55ffb378,.012f*r);
            paint.setStyle(Paint.Style.FILL);
            paint.setColor(active?Color.WHITE:0xddfff6e3);
            paint.setTextSize(.32f*r);
            c.drawText("FIRE",0,-(paint.ascent()+paint.descent())/2,paint);
            return;
        }
        disc(c,.975f*r,0x55152838,0x88cff6ff,.016f*r);
        disc(c,.64f*r,0x18000000,0x33b7eef9,.01f*r);
        arrow.rewind();
        arrow.moveTo(-.12f*r,-.76f*r);
        arrow.lineTo(0,-.86f*r);
        arrow.lineTo(.12f*r,-.76f*r);
        for (int direction : DIRECTIONS) {
            boolean lit=(bits & direction)!=0;
            if (lit) {
                paint.setColor(0x955ce8d9);
                paint.setStrokeWidth(.28f*r);
                c.drawArc(-.81f*r,-.81f*r,.81f*r,.81f*r,-116,52,false,paint);
            }
            paint.setStrokeWidth(.04f*r);
            paint.setColor(lit?Color.WHITE:0xaadff5ff);
            c.drawPath(arrow,paint);
            c.rotate(90);
        }
        c.translate(dx*r,dy*r);
        disc(c,.29f*r,active?0xaa49ccb9:0x487cacc4,active?0xff94ffeb:0x99def3ff,.019f*r);
    }
    private static final int[] DIRECTIONS={1,8,2,4};
}
