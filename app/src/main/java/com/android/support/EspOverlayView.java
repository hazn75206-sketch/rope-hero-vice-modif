package com.android.support;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.view.View;

public class EspOverlayView extends View {
    private static final int HEADER = 12;
    private static final int ENTITY = 42;
    private static final int MAX_ENTITIES = 48;
    private static final int BONES = 17;

    private static final int[][] BONE_LINKS = {
        {0, 1}, {1, 2}, {2, 3}, {3, 4},
        {2, 5}, {5, 6}, {6, 7},
        {2, 8}, {8, 9}, {9, 10},
        {0, 11}, {11, 12}, {12, 13},
        {0, 14}, {14, 15}, {15, 16}
    };

    private final Menu menu;
    private final float[] data = new float[HEADER + MAX_ENTITIES * ENTITY];
    private final Paint linePaint = new Paint();
    private final Paint boxPaint = new Paint();
    private final Paint vehiclePaint = new Paint();
    private final Paint skeletonPaint = new Paint();
    private final Paint healthBgPaint = new Paint();
    private final Paint healthPaint = new Paint();
    private final Paint fovPaint = new Paint();
    private final Paint lockPaint = new Paint();
    private boolean active;

    public EspOverlayView(Context context, Menu menu) {
        super(context);
        this.menu = menu;
        setFocusable(false);
        setClickable(false);
        setBackgroundColor(Color.TRANSPARENT);
        float density = getResources().getDisplayMetrics().density;
        initStroke(linePaint, Color.parseColor("#FFFF453A"), 2.2f * density);
        initStroke(boxPaint, Color.parseColor("#FF64D2FF"), 2.0f * density);
        initStroke(vehiclePaint, Color.parseColor("#FFFF9F0A"), 2.2f * density);
        initStroke(skeletonPaint, Color.parseColor("#FFFFD60A"), 1.8f * density);
        initStroke(fovPaint, Color.parseColor("#80FFFFFF"), 1.8f * density);
        initStroke(lockPaint, Color.parseColor("#FFFF453A"), 2.4f * density);
        healthBgPaint.setStyle(Paint.Style.FILL);
        healthBgPaint.setColor(Color.parseColor("#CC101010"));
        healthPaint.setStyle(Paint.Style.FILL);
        healthPaint.setColor(Color.parseColor("#FF32D74B"));
    }

    private void initStroke(Paint paint, int color, float width) {
        paint.setStyle(Paint.Style.STROKE);
        paint.setColor(color);
        paint.setStrokeWidth(width);
        paint.setAntiAlias(true);
        paint.setStrokeCap(Paint.Cap.ROUND);
    }

    @Override
    protected void onAttachedToWindow() {
        super.onAttachedToWindow();
        active = true;
        postInvalidateDelayed(33);
    }

    @Override
    protected void onDetachedFromWindow() {
        active = false;
        super.onDetachedFromWindow();
    }

    @Override
    protected void onSizeChanged(int w, int h, int oldw, int oldh) {
        super.onSizeChanged(w, h, oldw, oldh);
        if (w > 0 && h > 0 && menu != null) {
            menu.setEspScreen(w, h);
        }
    }

    @Override
    protected void onDraw(Canvas canvas) {
        super.onDraw(canvas);
        if (!active || menu == null) {
            return;
        }
        menu.getEspSnapshot(data);

        int count = (int) data[0];
        if (count < 0) count = 0;
        if (count > MAX_ENTITIES) count = MAX_ENTITIES;

        int flags = (int) data[8];
        float screenW = data[6] > 0f ? data[6] : getWidth();
        float screenH = data[7] > 0f ? data[7] : getHeight();
        float lineStart = data[10];
        if (lineStart < 0f) lineStart = 0f;
        if (lineStart > 100f) lineStart = 100f;
        float lineStartY = screenH * (1.0f - lineStart / 100.0f);
        int drawFlags = flags & 15;
        int aimFlags = flags & 48;

        if ((flags & 16) != 0) {
            canvas.drawCircle(screenW * 0.5f, screenH * 0.5f, data[1], fovPaint);
        }

        if (aimFlags != 0 && data[5] > 0.5f) {
            float lx = data[3];
            float ly = data[4];
            if (lx > -64f && lx < screenW + 64f && ly > -64f && ly < screenH + 64f) {
                float r = 14f * getResources().getDisplayMetrics().density;
                canvas.drawCircle(lx, ly, r, lockPaint);
                canvas.drawLine(lx - r, ly, lx + r, ly, lockPaint);
                canvas.drawLine(lx, ly - r, lx, ly + r, lockPaint);
            }
        }

        if (drawFlags == 0 || count == 0) {
            postInvalidateDelayed(33);
            return;
        }

        float density = getResources().getDisplayMetrics().density;
        for (int i = 0; i < count; i++) {
            int base = HEADER + i * ENTITY;
            float headX = data[base];
            float headY = data[base + 1];
            float feetX = data[base + 2];
            float feetY = data[base + 3];
            float hp = data[base + 4];
            int entityFlags = (int) data[base + 6];
            if ((entityFlags & 1) == 0) {
                continue;
            }
            if (Float.isNaN(headX) || Float.isNaN(headY) || Float.isNaN(feetX) || Float.isNaN(feetY)) {
                continue;
            }

            float topY = Math.min(headY, feetY);
            float bottomY = Math.max(headY, feetY);
            if (bottomY - topY < 4f) bottomY = topY + 4f;
            float centerX = (headX + feetX) * 0.5f;
            float boxH = bottomY - topY;
            boolean vehicle = (entityFlags & 4) != 0;
            float boxW = Math.max(12f * density, boxH * (vehicle ? 0.95f : 0.46f));
            float left = centerX - boxW * 0.5f;
            float right = centerX + boxW * 0.5f;
            boolean locked = (entityFlags & 2) != 0;

            if ((drawFlags & 1) != 0) {
                canvas.drawLine(screenW * 0.5f, lineStartY, centerX, bottomY, linePaint);
            }
            if ((drawFlags & 2) != 0) {
                canvas.drawRect(left, topY, right, bottomY, locked ? lockPaint : (vehicle ? vehiclePaint : boxPaint));
            }
            if ((drawFlags & 4) != 0) {
                float ratio = hp;
                if (ratio < 0f) ratio = 0f;
                if (ratio > 1f) ratio = 1f;
                float barW = Math.max(4f * density, boxW * 0.12f);
                float bx = left - 5f * density - barW;
                canvas.drawRect(bx, topY, bx + barW, bottomY, healthBgPaint);
                if (ratio > 0f) {
                    canvas.drawRect(bx, bottomY - boxH * ratio, bx + barW, bottomY, healthPaint);
                }
            }
            if ((drawFlags & 8) != 0 && !vehicle) {
                drawSkeleton(canvas, base + 8, screenW, screenH);
            }
        }
        postInvalidateDelayed(33);
    }

    private void drawSkeleton(Canvas canvas, int boneBase, float screenW, float screenH) {
        for (int i = 0; i < BONE_LINKS.length; i++) {
            int a = BONE_LINKS[i][0];
            int b = BONE_LINKS[i][1];
            if (a >= BONES || b >= BONES) {
                continue;
            }
            float x1 = data[boneBase + a * 2];
            float y1 = data[boneBase + a * 2 + 1];
            float x2 = data[boneBase + b * 2];
            float y2 = data[boneBase + b * 2 + 1];
            if (Float.isNaN(x1) || Float.isNaN(y1) || Float.isNaN(x2) || Float.isNaN(y2)) {
                continue;
            }
            if (!inside(x1, y1, screenW, screenH) || !inside(x2, y2, screenW, screenH)) {
                continue;
            }
            canvas.drawLine(x1, y1, x2, y2, skeletonPaint);
        }
    }

    private boolean inside(float x, float y, float w, float h) {
        return x > -128f && x < w + 128f && y > -128f && y < h + 128f;
    }
}
