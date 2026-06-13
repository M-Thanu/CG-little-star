/*  scene0.cpp  —  "Introduction"
    White background, black text, typewriter reveal.
    All positions use glutGet(GLUT_WINDOW_WIDTH/HEIGHT) so the
    layout stays centred in any window size including fullscreen.
*/

#include <GL/glut.h>
#include "star.h"
#include <cmath>
#include <string>
#include <vector>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
static const float PI0 = (float)M_PI;

// ════════════════════════════════════════════════════════════════
//  STATE
// ════════════════════════════════════════════════════════════════
static int   gTimer0     = 0;
static bool  s0ended     = false;
static bool  s0textDone  = false;
static int   s0charCount = 0;
static float s0fadeAlpha = 0.0f;
static const int CHAR_DELAY = 2;

// ════════════════════════════════════════════════════════════════
//  TEXT LINES
// ════════════════════════════════════════════════════════════════
static const std::vector<std::string> LINES = {
    "A little star, restless in the night sky,",
    "asks the Moon for permission to explore the world below.",
    "",
    "The Moon grants the wish and hands it a broken diamond —",
    "collect all its scattered fragments across every world,",
    "and you may find your way home.",
    "",
    "What follows is a journey through the ocean,",
    "a dark forest, and a glowing city,",
    "where the star faces currents, thickets, and temptation,",
    "slowly gathering the pieces it needs.",
    "",
    "In the end, the star ignites",
    "and rockets back to the sky.",
};

static int totalChars(){
    int n=0; for(auto& l:LINES) n+=(int)l.size(); return n;
}

// ════════════════════════════════════════════════════════════════
//  HELPERS — all use dynamic window size
// ════════════════════════════════════════════════════════════════

// Returns current window centre X
static float CX(){ return glutGet(GLUT_WINDOW_WIDTH)*0.5f; }
static float WH(){ return (float)glutGet(GLUT_WINDOW_HEIGHT); }

// Draw string horizontally centred around cx at height y
static void centreStr(const std::string& s, float cx, float y,
                       void* font, float r, float g, float b, float a){
    if(s.empty()) return;
    int w=0; for(char c:s) w+=glutBitmapWidth(font,(int)c);
    glColor4f(r,g,b,a);
    glRasterPos2f(cx-(float)w*0.5f, y);
    for(char c:s) glutBitmapCharacter(font,(int)c);
}

// Draw Bresenham line centred: from cx-halfW to cx+halfW at y
static void centreHLine(float cx, float y, float halfW){
    drawLine((int)(cx-halfW),(int)y,(int)(cx+halfW),(int)y);
}

static void drawDecoStar0(float cx, float cy, float r){
    const int n=5;
    for(int i=0;i<n;i++){
        float a0=-PI0/2.0f+i*2.0f*PI0/n;
        float a1=a0+PI0/n, a2=a0+2.0f*PI0/n;
        int x0=(int)(cx+cosf(a0)*r),       y0=(int)(cy+sinf(a0)*r);
        int x1=(int)(cx+cosf(a1)*r*0.42f), y1=(int)(cy+sinf(a1)*r*0.42f);
        int x2=(int)(cx+cosf(a2)*r),       y2=(int)(cy+sinf(a2)*r);
        drawLine(x0,y0,x1,y1); drawLine(x1,y1,x2,y2);
    }
}

// ════════════════════════════════════════════════════════════════
//  INIT
// ════════════════════════════════════════════════════════════════
void scene0_init(){
    gTimer0=0; s0ended=false; s0textDone=false;
    s0charCount=0; s0fadeAlpha=0.0f;
}

// ════════════════════════════════════════════════════════════════
//  DISPLAY
// ════════════════════════════════════════════════════════════════
void scene0_display(){
    float cx  = CX();
    float wh  = WH();
    float ww  = (float)glutGet(GLUT_WINDOW_WIDTH);

    // Update projection to match actual window size so coords are correct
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

    // Scale all Y positions proportionally to window height
    float sy = wh/600.0f;

    void* titleFont  = GLUT_BITMAP_TIMES_ROMAN_24;
    void* bodyFont   = GLUT_BITMAP_HELVETICA_18;
    void* promptFont = GLUT_BITMAP_HELVETICA_12;

    // ── Title ─────────────────────────────────────────────────
    glColor4f(0,0,0,1);
    centreStr("The Little Star's Journey", cx, wh-38*sy,
              titleFont, 0,0,0,1);

    glColor3f(0,0,0);
    centreHLine(cx, wh-48*sy, 140);
    drawDecoStar0(cx, wh-60*sy, 6);

    // ── Body text (typewriter) ────────────────────────────────
    float topY  = wh - 80*sy;
    float lineH = 28.0f*sy;
    int charsLeft = s0charCount;

    for(int li=0;li<(int)LINES.size();li++){
        if(charsLeft<=0) break;
        float y = topY - li*lineH;
        const std::string& line=LINES[li];
        if(line.empty()) continue;
        int show=(charsLeft>=(int)line.size())?(int)line.size():charsLeft;
        charsLeft-=show;
        centreStr(line.substr(0,show), cx, y, bodyFont, 0,0,0,1);
    }

    // ── "Press SPACE to begin" ────────────────────────────────
    if(s0textDone){
        float blink=0.5f+0.5f*sinf(gTimer0*0.08f);
        std::string prompt="***";
        int pw=0; for(char c:prompt) pw+=glutBitmapWidth(promptFont,(int)c);
        glColor4f(0,0,0,blink);
        glRasterPos2f(cx-(float)pw*0.5f, 28.0f*sy);
        for(char c:prompt) glutBitmapCharacter(promptFont,(int)c);
        glColor4f(0,0,0,blink*0.5f);
        drawCircle((int)(cx-pw*0.5f-14),(int)(32*sy),2);
        drawCircle((int)(cx+pw*0.5f+14),(int)(32*sy),2);
    }

    // ── Fade overlay ──────────────────────────────────────────
    if(s0fadeAlpha>0.0f){
        glColor4f(1,1,1,s0fadeAlpha);
        glBegin(GL_QUADS);
        glVertex2f(0,0); glVertex2f(ww,0);
        glVertex2f(ww,wh); glVertex2f(0,wh);
        glEnd();
    }

    glDisable(GL_BLEND);
}

// ════════════════════════════════════════════════════════════════
//  KEYBOARD
// ════════════════════════════════════════════════════════════════
void scene0_key(unsigned char key, int /*x*/, int /*y*/){
    if(key==' '){
        if(!s0textDone){ s0charCount=totalChars(); s0textDone=true; }
        else if(s0fadeAlpha<0.01f) s0fadeAlpha=0.01f;
    }
}

// ════════════════════════════════════════════════════════════════
//  UPDATE
// ════════════════════════════════════════════════════════════════
void scene0_update(int){
    if(s0ended) return;
    gTimer0++;
    if(!s0textDone){
        if(gTimer0%CHAR_DELAY==0){
            s0charCount++;
            if(s0charCount>=totalChars()){ s0charCount=totalChars(); s0textDone=true; }
        }
    }
    // Auto-advance 5s after text finishes
    if(s0textDone && s0fadeAlpha<0.01f){
        int textFinishFrame=totalChars()*CHAR_DELAY;
        if(gTimer0>textFinishFrame+300) s0fadeAlpha=0.01f;
    }
    if(s0fadeAlpha>=0.01f){
        s0fadeAlpha+=0.018f;
        if(s0fadeAlpha>=1.0f && !s0ended){ s0ended=true; triggerSceneEnd(); }
    }
}