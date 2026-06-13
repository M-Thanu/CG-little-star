#pragma once
#include <GL/glut.h>
#include <cmath>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
static const float _PI = (float)M_PI;

struct StarFace {
    float eyeScaleX  = 1.0f;
    float eyeScaleY  = 1.0f;
    float pupilOffX  = 0.0f;
    float pupilOffY  = 0.0f;
    float mouthCurve = 0.5f;
    float browShear  = 0.0f;
};

inline StarFace exprNeutral()    { return {1.0f,1.0f, 0, 0,  0.2f, 0.00f}; }
inline StarFace exprHappy()      { return {1.0f,1.1f, 0, 1,  1.0f, 0.00f}; }
inline StarFace exprExcited()    { return {1.0f,1.7f, 0, 2,  1.0f, 0.00f}; }
inline StarFace exprBored()      { return {1.0f,0.5f, 0,-1, -0.4f, 0.25f}; }
inline StarFace exprSad()        { return {1.0f,0.7f, 0,-1, -1.0f, 0.30f}; }
inline StarFace exprScared()     { return {1.3f,1.5f, 0,-2,  0.0f, 0.00f}; }
inline StarFace exprDetermined() { return {1.0f,0.5f, 0, 1,  0.1f,-0.28f}; }

inline void myPutPixel(int x,int y){
    glBegin(GL_POINTS); glVertex2i(x,y); glEnd();
}

inline void drawLine(int x0,int y0,int x1,int y1){
    int dx=abs(x1-x0),dy=abs(y1-y0);
    int sx=x0<x1?1:-1,sy=y0<y1?1:-1,err=dx-dy;
    while(true){
        myPutPixel(x0,y0);
        if(x0==x1&&y0==y1) break;
        int e2=2*err;
        if(e2>-dy){err-=dy;x0+=sx;}
        if(e2< dx){err+=dx;y0+=sy;}
    }
}

inline void drawCircle(int cx,int cy,int r){
    if(r<=0) return;
    int x=0,y=r,d=1-r;
    auto p=[&](int px,int py){
        myPutPixel(cx+px,cy+py);myPutPixel(cx-px,cy+py);
        myPutPixel(cx+px,cy-py);myPutPixel(cx-px,cy-py);
        myPutPixel(cx+py,cy+px);myPutPixel(cx-py,cy+px);
        myPutPixel(cx+py,cy-px);myPutPixel(cx-py,cy-px);
    };
    while(x<=y){p(x,y);if(d<0)d+=2*x+3;else{d+=2*(x-y)+5;y--;}x++;}
}

inline void fillCircle(float cx,float cy,float r,int seg=40){
    glBegin(GL_POLYGON);
    for(int i=0;i<seg;i++){
        float a=2.0f*_PI*i/seg;
        glVertex2f(cx+cosf(a)*r,cy+sinf(a)*r);
    }
    glEnd();
}

inline void fillEllipse(float cx,float cy,float rx,float ry,int seg=48){
    glBegin(GL_POLYGON);
    for(int i=0;i<seg;i++){
        float a=2.0f*_PI*i/seg;
        glVertex2f(cx+cosf(a)*rx,cy+sinf(a)*ry);
    }
    glEnd();
}

// ── PROPER filled 5-point star ────────────────────────────────
// GL_POLYGON is CONCAVE for star shapes.
// OpenGL's fan triangulation from vertex[0] produces a visible
// internal triangle on concave polygons.
//
// Fix: manually decompose into convex primitives:
//   5 spike triangles (center → outer tip → left inner → right inner)
//   1 center pentagon (5 inner vertices)
//
// Angle formula kept identical to reference: i * PI/n, step = π/n
// ─────────────────────────────────────────────────────────────
inline void drawStarBody(float outerR, float innerR)
{
    const int n=5;
    float vx[10],vy[10];
    for(int i=0;i<10;i++){
        float angle = i*_PI/n;           // reference formula: step = π/n
        float r     = (i%2==0)?outerR:innerR;
        // rotate -π/2 so first tip points straight up
        float raw_x = cosf(angle)*r;
        float raw_y = sinf(angle)*r;
        vx[i] =  raw_x*cosf(-_PI/2.0f) - raw_y*sinf(-_PI/2.0f);
        vy[i] =  raw_x*sinf(-_PI/2.0f) + raw_y*cosf(-_PI/2.0f);
    }
    // 5 spike triangles
    glBegin(GL_TRIANGLES);
    for(int i=0;i<n;i++){
        int oi = i*2;
        int il = (i*2+1)%10;
        int ir = (i*2+9)%10;
        glVertex2f(0,0);      glVertex2f(vx[oi],vy[oi]); glVertex2f(vx[il],vy[il]);
        glVertex2f(0,0);      glVertex2f(vx[oi],vy[oi]); glVertex2f(vx[ir],vy[ir]);
    }
    glEnd();
    // center pentagon
    glBegin(GL_POLYGON);
    for(int i=0;i<n;i++) glVertex2f(vx[i*2+1],vy[i*2+1]);
    glEnd();
}

inline void outlineStarBody(float outerR,float innerR){
    const int n=5;
    float vx[10],vy[10];
    for(int i=0;i<10;i++){
        float angle=i*_PI/n;
        float r=(i%2==0)?outerR:innerR;
        float rx=cosf(angle)*r, ry=sinf(angle)*r;
        vx[i]=rx*cosf(-_PI/2.0f)-ry*sinf(-_PI/2.0f);
        vy[i]=rx*sinf(-_PI/2.0f)+ry*cosf(-_PI/2.0f);
    }
    for(int i=0;i<10;i++){
        int j=(i+1)%10;
        drawLine((int)vx[i],(int)vy[i],(int)vx[j],(int)vy[j]);
    }
}

inline void drawStarFace(const StarFace& f){
    float outerR=44,innerR=18;

    // glow
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(1.0f,0.95f,0.30f,0.18f);
    glPushMatrix(); glScalef(1.22f,1.22f,1); drawStarBody(outerR,innerR); glPopMatrix();
    glDisable(GL_BLEND);

    // body
    glColor3f(1.0f,0.88f,0.12f); drawStarBody(outerR,innerR);
    // highlight
    glColor3f(1.0f,0.97f,0.62f);
    glPushMatrix(); glScalef(0.62f,0.62f,1); drawStarBody(outerR,innerR); glPopMatrix();
    // outline
    glColor3f(0.88f,0.64f,0.0f); outlineStarBody(outerR,innerR);

    // eyes
    float ew=outerR*0.14f*f.eyeScaleX, eh=outerR*0.18f*f.eyeScaleY;
    float eyY=outerR*0.08f, ex=outerR*0.28f;
    glColor3f(1,1,1); fillEllipse(-ex,eyY,ew,eh); fillEllipse(ex,eyY,ew,eh);

    float pr=outerR*0.08f;
    float px=f.pupilOffX*outerR*0.10f, py=f.pupilOffY*outerR*0.06f;
    glColor3f(0.08f,0.04f,0.10f);
    fillCircle(-ex+px,eyY+py,pr); fillCircle(ex+px,eyY+py,pr);
    glColor3f(1,1,1);
    fillCircle(-ex+px+2,eyY+py+2,pr*0.38f);
    fillCircle( ex+px+2,eyY+py+2,pr*0.38f);

    // brows
    glColor3f(0.15f,0.08f,0.0f);
    float bs=f.browShear, bY0=outerR*0.28f, bY1=outerR*0.36f;
    drawLine((int)(-outerR*0.38f+bs*bY0),(int)bY0,(int)(-outerR*0.18f+bs*bY1),(int)bY1);
    drawLine((int)( outerR*0.18f-bs*bY1),(int)bY1,(int)( outerR*0.38f-bs*bY0),(int)bY0);

    // mouth
    glColor3f(0.15f,0.06f,0.0f);
    float mY=-outerR*0.20f, midY=mY-outerR*0.10f*f.mouthCurve;
    drawLine((int)(-outerR*0.22f),(int)mY,(int)(0),(int)midY);
    drawLine((int)(0),(int)midY,  (int)(outerR*0.22f),(int)mY);
}

extern int  currentScene;
extern void triggerSceneEnd();