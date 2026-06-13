/*  scene6.cpp  —  "End Credits"
    White background, black text.
    All positions use glutGet(GLUT_WINDOW_WIDTH/HEIGHT) so the
    layout stays centred in any window size including fullscreen.
*/

#include <GL/glut.h>
#include "star.h"
#include <cmath>
#include <string>
#include <cstdlib>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
static const float PI6 = (float)M_PI;

// ════════════════════════════════════════════════════════════════
//  STATE
// ════════════════════════════════════════════════════════════════
static int   gTimer6 = 0;
static float fadeIn  = 0.0f;
static bool  s6ended = false;

// ════════════════════════════════════════════════════════════════
//  HELPERS — all use dynamic window size
// ════════════════════════════════════════════════════════════════
static float CX6(){ return glutGet(GLUT_WINDOW_WIDTH)*0.5f; }

static void centreStr6(const std::string& s, float cx, float y,
                        void* font, float r, float g, float b, float a){
    if(s.empty()) return;
    int w=0; for(char c:s) w+=glutBitmapWidth(font,(int)c);
    glColor4f(r,g,b,a);
    glRasterPos2f(cx-(float)w*0.5f, y);
    for(char c:s) glutBitmapCharacter(font,(int)c);
}

static void centreHLine6(float cx, float y, float halfW){
    drawLine((int)(cx-halfW),(int)y,(int)(cx+halfW),(int)y);
}

static void decoStar6(float cx, float cy, float r){
    const int n=5;
    for(int i=0;i<n;i++){
        float a0=-PI6/2.0f+i*2.0f*PI6/n;
        float a1=a0+PI6/n, a2=a0+2.0f*PI6/n;
        int x0=(int)(cx+cosf(a0)*r),       y0=(int)(cy+sinf(a0)*r);
        int x1=(int)(cx+cosf(a1)*r*0.42f), y1=(int)(cy+sinf(a1)*r*0.42f);
        int x2=(int)(cx+cosf(a2)*r),       y2=(int)(cy+sinf(a2)*r);
        drawLine(x0,y0,x1,y1); drawLine(x1,y1,x2,y2);
    }
}

// ════════════════════════════════════════════════════════════════
//  INIT
// ════════════════════════════════════════════════════════════════
void scene6_init(){
    gTimer6=0; fadeIn=0.0f; s6ended=false;
}

// ════════════════════════════════════════════════════════════════
//  DISPLAY
// ════════════════════════════════════════════════════════════════
void scene6_display(){
    float cx = CX6();
    float ww = (float)glutGet(GLUT_WINDOW_WIDTH);
    float wh = (float)glutGet(GLUT_WINDOW_HEIGHT);

    // Update projection to match actual window size
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluOrtho2D(0, ww, 0, wh);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    glClearColor(1.0f,1.0f,1.0f,1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    glClearColor(0.0f,0.0f,0.0f,1.0f);

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);

    // Scale Y positions proportionally to window height
    float sy = wh/600.0f;
    float a  = fadeIn;

    void* big    = GLUT_BITMAP_TIMES_ROMAN_24;
    void* mid    = GLUT_BITMAP_HELVETICA_18;
    void* small2 = GLUT_BITMAP_HELVETICA_12;

    // ── "The End" ─────────────────────────────────────────────
    centreStr6("The End", cx, 530*sy, big, 0,0,0,a);

    glColor4f(0,0,0,a);
    centreHLine6(cx, 512*sy, 120);
    decoStar6(cx-128*1, 512*sy, 6);
    decoStar6(cx+128*1, 512*sy, 6);

    // ── Moral ─────────────────────────────────────────────────
    centreStr6("Moral of the Story", cx, 470*sy, mid, 0,0,0,a);

    glColor4f(0,0,0,a*0.45f);
    centreHLine6(cx, 458*sy, 80);

    centreStr6("\"You need to explore, face every challenge,",
               cx, 430*sy, mid, 0,0,0,a);
    centreStr6("and put in the effort to reach your goal.\"",
               cx, 404*sy, mid, 0,0,0,a);

    // ── Separator ─────────────────────────────────────────────
    glColor4f(0,0,0,a*0.30f);
    centreHLine6(cx, 378*sy, 60);
    glColor4f(0,0,0,a);
    decoStar6(cx, 374*sy, 5);

    // ── Thank You ─────────────────────────────────────────────
    centreStr6("Thank You", cx, 340*sy, big, 0,0,0,a);

    // ── Group credit ──────────────────────────────────────────
    centreStr6("Group  38", cx, 295*sy, mid, 0,0,0,a);

    // ── Footer stars ──────────────────────────────────────────
    glColor4f(0,0,0,a*0.55f);
    decoStar6(cx-30, 240*sy, 7);
    decoStar6(cx,    228*sy, 9);
    decoStar6(cx+30, 240*sy, 7);

    // ── "Press SPACE to exit" ─────────────────────────────────
    if(a>0.85f){
        float blink=0.4f+0.4f*sinf(gTimer6*0.07f);
        centreStr6("***", cx, 48*sy,
                   small2, 0,0,0,blink);
    }

    glDisable(GL_BLEND);
}

// ════════════════════════════════════════════════════════════════
//  KEYBOARD
// ════════════════════════════════════════════════════════════════
void scene6_key(unsigned char key, int /*x*/, int /*y*/){
    if((key==' '||key=='q'||key=='Q') && !s6ended){
        s6ended=true; exit(0);
    }
}

// ════════════════════════════════════════════════════════════════
//  UPDATE
// ════════════════════════════════════════════════════════════════
void scene6_update(int){
    if(s6ended) return;
    gTimer6++;
    if(fadeIn<1.0f){ fadeIn+=0.011f; if(fadeIn>1.0f) fadeIn=1.0f; }
}