/*  scene1.cpp  –  "Birth and Fall"
    Duration : ~60s at 60fps (3600 frames)

    Phases
    ──────
    PH_INTRO      0–300    fade in, star bobs happily         (5s)
    PH_BORED      300–900  star wanders near galaxy           (10s)
    PH_APPROACH   900–1380 star glides toward moon            (8s)
    PH_STAR_TALK  1380–1860 star bobs + mouth shears          (8s)
    PH_MOON_TALK  1860–2520 moon mouth shears                 (11s)
    PH_DIAMOND    2520–3000 diamond gift, composite T*R*S     (8s)
    PH_GOODBYE    3000–3360 star waves, reflection            (6s)
    PH_BREAK      3360–3480 diamond shatters into 3 pieces    (2s)
    PH_FALL       3480–3600 star falls, C-S trail, flash      (2s)

    Lecture concepts
    ────────────────
    Drawing   : Bresenham line, Midpoint circle
    Filling   : GL_POLYGON scan-line fill (sky, moon, diamond pieces)
    Transform : Translation, Rotation, Scaling, Shear matrix,
                Reflection (negative scaleX), Composite T*R*S
    Clipping  : Cohen-Sutherland on fall trail
    Animation : Double buffer, Squash & stretch, Anticipation,
                Follow-through, Periodic twinkle
*/

#include <GL/glut.h>
#include "star.h"
#include <cmath>
#include <vector>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
static const float PI = (float)M_PI;

// ════════════════════════════════════════════════════════════════
//  PHASES
// ════════════════════════════════════════════════════════════════
enum Phase {
    PH_INTRO=0, PH_BORED, PH_APPROACH,
    PH_STAR_TALK, PH_MOON_TALK,
    PH_DIAMOND, PH_GOODBYE,
    PH_BREAK, PH_FALL
};
static Phase phase   = PH_INTRO;
static int   phTimer = 0;
static int   gTimer  = 0;

// ════════════════════════════════════════════════════════════════
//  BACKGROUND
// ════════════════════════════════════════════════════════════════
struct TinyStar { float x,y,r,ph; };
static TinyStar tStars[28]={
    {55,560,2,.0f},{130,540,2,.8f},{200,555,2,1.6f},{280,570,2,2.4f},
    {360,545,2,.4f},{440,560,3,1.1f},{510,535,2,2.0f},{600,550,2,.5f},
    {680,540,2,1.3f},{740,525,3,1.9f},{90,505,2,.9f},{175,520,2,.2f},
    {250,540,2,1.7f},{390,515,2,.6f},{470,530,2,2.2f},{555,510,2,.3f},
    {630,525,2,1.4f},{710,505,2,2.5f},{760,545,2,.7f},{40,530,2,1.0f},
    {310,500,2,2.1f},{530,495,2,.4f},{670,490,2,1.8f},{750,500,2,.9f},
    {100,475,2,1.5f},{420,480,2,.1f},{580,470,2,2.3f},{720,475,2,.6f}
};

struct Fellow { float x,y,sz,ph; };
static Fellow fellows[6]={
    {600,490,9,.0f},{635,455,7,1.2f},{660,510,8,.6f},
    {580,460,6,1.9f},{680,470,7,.3f},{710,510,5,2.4f}
};

static float galaxyAngle=0, nebulaAlpha=0;

static void drawBackground(){
    glColor3f(0.02f,0.01f,0.12f);
    glBegin(GL_QUADS);
    glVertex2i(0,300);glVertex2i(800,300);glVertex2i(800,600);glVertex2i(0,600);
    glEnd();
    glColor3f(0.04f,0.02f,0.18f);
    glBegin(GL_QUADS);
    glVertex2i(0,0);glVertex2i(800,0);glVertex2i(800,300);glVertex2i(0,300);
    glEnd();

    // subtle milky-way haze — soft blue-white only
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(0.55f,0.70f,1.00f, nebulaAlpha*0.07f); fillEllipse(400,350,240,80);
    glDisable(GL_BLEND);
}

// Scorpius constellation — realistic scorpion shape,
// slowly rotates around its center.
// Positioned at middle-right of screen (pivot ~660, 340).
//
// Star layout (local coords, pivot = centroid of body):
//   Claws  : 0(left claw), 1(head), 2(right claw)
//   Body   : 3(Antares/heart), 4,5,6 (body segments)
//   Tail   : 7,8,9,10 (tail curl), 11 (stinger tip)
//
// Lines: 0-1, 1-2 (claws),
//        1-3,3-4,4-5,5-6,6-7 (body down),
//        7-8,8-9,9-10,10-11  (tail curl right then up)
static void drawGalaxy(float angle){
    glPushMatrix();
    // centre of rotation — middle-right of screen
    glTranslatef(660, 330, 0);
    glRotatef(angle, 0, 0, 1);   // rotation matrix — slowly spins

    // Scorpius star local positions (relative to pivot)
    // scaled to fit nicely: ~130px tall
    static const float sx[12]={
        -28,-8, 12,   // 0,1,2  claws
         -5, -2, -4, -8,  // 3,4,5,6  body
         -8,  4, 18, 28, 32  // 7,8,9,10,11  tail
    };
    static const float sy[12]={
        -60,-72,-60,  // claws (top)
        -42,-18,  8, 32,  // body going down
         52, 68, 74, 65, 50  // tail curling right then up
    };

    // ── connecting lines (Bresenham) ─────────────────────────
    glColor3f(0.55f,0.65f,0.95f);
    // claws
    drawLine((int)sx[0],(int)sy[0],(int)sx[1],(int)sy[1]);
    drawLine((int)sx[1],(int)sy[1],(int)sx[2],(int)sy[2]);
    // body chain
    int body[]={1,3,4,5,6,7,8,9,10,11};
    for(int i=0;i<9;i++)
        drawLine((int)sx[body[i]],(int)sy[body[i]],
                 (int)sx[body[i+1]],(int)sy[body[i+1]]);

    // ── star nodes ───────────────────────────────────────────
    // sizes: Antares (index 3) is brightest/biggest,
    //        claws and tail slightly smaller
    float sizes[12]={5,5,5, 9,5,4,4, 4,4,5,4,4};
    float brt[12]  ={0.8f,0.85f,0.8f, 1.0f,0.85f,0.8f,0.8f,
                     0.8f,0.82f,0.85f,0.8f,0.8f};

    for(int i=0;i<12;i++){
        float sz=sizes[i], b=brt[i];
        glPushMatrix();
        glTranslatef(sx[i],sy[i],0);

        // halo (Midpoint Circle — 8-way symmetry)
        glColor3f(b*0.4f, b*0.4f, b*0.55f);
        drawCircle(0,0,(int)(sz*1.8f));

        // star node — filled small star (scan-line fill)
        // Antares gets a warm reddish tint
        if(i==3) glColor3f(1.0f,0.55f,0.35f);
        else     glColor3f(b, b, b*0.88f);
        drawStarBody(sz*2.0f, sz*0.85f);
        fillCircle(0,0,sz*0.6f);

        glPopMatrix();
    }

    // label "Scorpius" — small text near top of constellation
    glColor3f(0.45f,0.52f,0.80f);
    glRasterPos2f(-20,-95);
    const char* lbl="Scorpius";
    for(const char* c=lbl;*c;c++)
        glutBitmapCharacter(GLUT_BITMAP_HELVETICA_10,*c);

    glPopMatrix();
}

static void drawPlanets(){
    // Planet 1 — brownish with ring
    glColor3f(0.68f,0.44f,0.28f); fillCircle(265,530,14);
    glColor3f(0.58f,0.36f,0.20f); fillCircle(270,527,9);
    glColor3f(0.75f,0.55f,0.38f);
    { float px=265+30,py=530;
      for(int i=1;i<=40;i++){
          float a=2*PI*i/40;
          float nx=265+cosf(a)*30,ny=530+sinf(a)*9;
          drawLine((int)px,(int)py,(int)nx,(int)ny); px=nx;py=ny;
      }
    }
    // Planet 2 — blue
    glColor3f(0.32f,0.52f,0.76f); fillCircle(745,390,10);
    glColor3f(0.48f,0.68f,0.88f); fillCircle(742,393,6);
}

static void drawTinyStars(float t){
    for(auto& s:tStars){
        float tw=0.55f+0.45f*sinf(t*2.8f+s.ph);
        glColor3f(tw,tw,tw*0.85f);
        drawCircle((int)s.x,(int)s.y,(int)(s.r*tw+0.5f));
        if(tw>0.85f){
            int sz=(int)(s.r*1.8f);
            drawLine((int)s.x-sz,(int)s.y,(int)s.x+sz,(int)s.y);
            drawLine((int)s.x,(int)s.y-sz,(int)s.x,(int)s.y+sz);
        }
    }
}

static void drawFellows(float t){
    // constellation lines
    glColor3f(0.32f,0.32f,0.58f);
    int pairs[5][2]={{0,1},{1,2},{0,3},{1,4},{2,5}};
    for(auto& p:pairs)
        drawLine((int)fellows[p[0]].x,(int)fellows[p[0]].y,
                 (int)fellows[p[1]].x,(int)fellows[p[1]].y);
    for(auto& f:fellows){
        float tw=0.78f+0.22f*sinf(t*3.0f+f.ph);
        glPushMatrix();
        glTranslatef(f.x,f.y,0);
        glScalef(tw,tw,1);               // scaling — periodic twinkle
        glColor3f(0.88f,0.86f,1.0f);
        drawStarBody(f.sz*2.2f,f.sz*0.9f);
        glColor3f(1.0f,1.0f,0.78f);
        fillCircle(0,0,f.sz*0.65f);
        glPopMatrix();
    }
}

// ════════════════════════════════════════════════════════════════
//  MOON  (original simple version)
// ════════════════════════════════════════════════════════════════
static float moonX=150,moonY=430,moonScale=1,moonShear=0;

static void drawMoon(){
    glPushMatrix();
    glTranslatef(moonX,moonY,0);
    glScalef(moonScale,moonScale,1);   // scaling — breathing

    // body (scan-line fill)
    glColor3f(0.96f,0.94f,0.72f); fillCircle(0,0,62);
    // inner glow
    glColor3f(1.0f,0.98f,0.85f);  fillCircle(-8,8,44);
    // crescent shadow (flood-fill concept: darker overlay)
    glColor3f(0.04f,0.04f,0.18f); fillCircle(20,-5,54);

    // craters (Midpoint Circle)
    glColor3f(0.80f,0.78f,0.60f);
    drawCircle(-28,22,7); drawCircle(-22,15,4); drawCircle(-35,8,5);

    // eye
    glColor3f(0.15f,0.10f,0.05f); fillCircle(-30,12,5.5f);
    glColor3f(0.95f,0.90f,0.70f); fillCircle(-28,14,2.0f);

    // mouth with shear: x' = x + moonShear*y
    glColor3f(0.15f,0.10f,0.05f);
    float mp[3][2]={{-40,-5},{-26,-12},{-14,-5}};
    for(int i=0;i<2;i++){
        drawLine((int)(mp[i][0]  +moonShear*mp[i][1]),  (int)mp[i][1],
                 (int)(mp[i+1][0]+moonShear*mp[i+1][1]),(int)mp[i+1][1]);
    }

    // blush
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(1.0f,0.6f,0.5f,0.20f); fillCircle(-20,-2,10);
    glDisable(GL_BLEND);

    glPopMatrix();
}

// ════════════════════════════════════════════════════════════════
//  DIAMOND  +  BREAK PIECES
// ════════════════════════════════════════════════════════════════
static float diaX=152,diaY=432,diaScale=0,diaAngle=0;
static bool  diaVisible=false;

// 3 broken pieces — each has own position, velocity, rotation
struct DiaPiece {
    float x,y;        // world position
    float vx,vy;      // velocity
    float angle,va;   // rotation angle and angular velocity
    float r,g,b;      // tint per piece
    bool  active;
};
static DiaPiece pieces[3];
static bool breakStarted=false;

static void drawDiamondFull(){
    if(!diaVisible) return;
    glPushMatrix();
    glTranslatef(diaX,diaY,0);   // T
    glRotatef(diaAngle,0,0,1);   // R
    glScalef(diaScale,diaScale,1); // S  → composite T*R*S

    glColor3f(0.50f,0.82f,1.0f);
    glBegin(GL_POLYGON);
    glVertex2f(-18,4);glVertex2f(-10,18);glVertex2f(10,18);
    glVertex2f(18,4); glVertex2f(10,-2); glVertex2f(-10,-2);
    glEnd();
    glColor3f(0.28f,0.62f,0.95f);
    glBegin(GL_POLYGON);
    glVertex2f(-18,4);glVertex2f(-10,-2);glVertex2f(0,-24);
    glVertex2f(10,-2);glVertex2f(18,4);
    glEnd();
    glColor3f(0.12f,0.42f,0.82f);
    drawLine(-18,4, 0,-24); drawLine(18,4,  0,-24);
    drawLine(-10,-2,0,-24); drawLine(10,-2, 0,-24);
    drawLine(-18,4,-10,18); drawLine(18,4,  10,18);
    drawLine(-10,18,10,18);
    drawLine(-10,18,0,-24); drawLine(10,18, 0,-24);
    glColor3f(0.82f,0.96f,1.0f);
    drawLine(-18,4,-25,4); drawLine(-18,4,-18,11);
    drawLine( 18,4, 25,4); drawLine( 18,4, 18,11);
    drawLine(  0,18, 0,26);

    glPopMatrix();
}

// Draw one broken shard (simple triangle)
static void drawShard(const DiaPiece& p){
    if(!p.active) return;
    glPushMatrix();
    glTranslatef(p.x,p.y,0);
    glRotatef(p.angle,0,0,1);

    glColor3f(p.r,p.g,p.b);
    glBegin(GL_TRIANGLES);
    glVertex2f( 0, 14);
    glVertex2f(-12,-8);
    glVertex2f( 12,-8);
    glEnd();

    glColor3f(p.r*0.6f,p.g*0.6f,p.b*0.6f);
    drawLine( 0, 14,-12,-8);
    drawLine(-12,-8, 12,-8);
    drawLine( 12,-8,  0, 14);
    // inner facet
    drawLine(0,14,0,-8);
    glPopMatrix();
}

// ════════════════════════════════════════════════════════════════
//  COHEN-SUTHERLAND  fall trail
// ════════════════════════════════════════════════════════════════
static const float CSX0=0,CSX1=800,CSY0=0,CSY1=600;
static int csCode(float x,float y){
    int c=0;
    if(x<CSX0)c|=1; else if(x>CSX1)c|=2;
    if(y<CSY0)c|=4; else if(y>CSY1)c|=8;
    return c;
}
static bool csClip(float&x0,float&y0,float&x1,float&y1){
    int c0=csCode(x0,y0),c1=csCode(x1,y1);
    for(;;){
        if(!(c0|c1)) return true;
        if(c0&c1)    return false;
        int out=c0?c0:c1; float x,y;
        if     (out&8){x=x0+(x1-x0)*(CSY1-y0)/(y1-y0);y=CSY1;}
        else if(out&4){x=x0+(x1-x0)*(CSY0-y0)/(y1-y0);y=CSY0;}
        else if(out&2){y=y0+(y1-y0)*(CSX1-x0)/(x1-x0);x=CSX1;}
        else          {y=y0+(y1-y0)*(CSX0-x0)/(x1-x0);x=CSX0;}
        if(out==c0){x0=x;y0=y;c0=csCode(x0,y0);}
        else       {x1=x;y1=y;c1=csCode(x1,y1);}
    }
}
static void drawFallTrail(float sx,float sy,float ang,float len){
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    for(int i=0;i<8;i++){
        float a=ang*PI/180.0f+PI/2.0f+(i-3.5f)*0.14f;
        float x0=sx,y0=sy;
        float x1=sx+cosf(a)*len*(1.0f-i*0.09f);
        float y1=sy+sinf(a)*len*(1.0f-i*0.09f);
        if(csClip(x0,y0,x1,y1)){
            glColor4f(1.0f,0.90f,0.30f,(1.0f-i*0.12f)*0.80f);
            drawLine((int)x0,(int)y0,(int)x1,(int)y1);
        }
    }
    glDisable(GL_BLEND);
}

// ════════════════════════════════════════════════════════════════
//  MAIN STAR STATE
// ════════════════════════════════════════════════════════════════
static float starX=430,starY=300;
static float starSX=1,starSY=1,starAngle=0,starShear=0;
static StarFace starFace;

// Boredom wander waypoints
static float wpX[5]={430,560,600,490,370};
static float wpY[5]={300,360,440,400,345};
static int   wpIdx=0;

// Transition
static float fadeAlpha=1,flashAlpha=0;
static bool  ended=false;
// Fall physics
static float fallVX=0,fallVY=0,fallGrav=0;

// ════════════════════════════════════════════════════════════════
//  INIT
// ════════════════════════════════════════════════════════════════
void scene1_init(){
    phase=PH_INTRO; phTimer=0; gTimer=0;
    starX=430;starY=300;starSX=1;starSY=1;starAngle=0;starShear=0;
    starFace=exprHappy();
    moonScale=1;moonShear=0;
    diaX=152;diaY=432;diaScale=0;diaAngle=0;diaVisible=false;
    breakStarted=false;
    for(auto& p:pieces) p.active=false;
    galaxyAngle=0;nebulaAlpha=0;
    fadeAlpha=1;flashAlpha=0;ended=false;
    fallVX=0;fallVY=0;fallGrav=0;
    wpIdx=0;
}

// ════════════════════════════════════════════════════════════════
//  DISPLAY
// ════════════════════════════════════════════════════════════════
void scene1_display(){
    float t=gTimer*0.016f;

    drawBackground();
    drawGalaxy(galaxyAngle);
    drawPlanets();
    drawTinyStars(t);
    drawFellows(t);
    drawMoon();

    // diamond — whole or broken
    if(phase==PH_BREAK || phase==PH_FALL){
        for(auto& p:pieces) drawShard(p);
    } else {
        drawDiamondFull();
    }

    // fall trail
    if(phase==PH_FALL)
        drawFallTrail(starX,starY,starAngle,80.0f+phTimer*2.0f);

    // main star
    glPushMatrix();
    glTranslatef(starX,starY,0);
    glRotatef(starAngle,0,0,1);
    glScalef(starSX,starSY,1);
    if(starShear!=0){
        float m[16]={1,0,0,0,starShear,1,0,0,0,0,1,0,0,0,0,1};
        glMultMatrixf(m);
    }
    drawStarFace(starFace);
    glPopMatrix();

    // fade overlay
    if(fadeAlpha>0){
        glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        glColor4f(0,0,0,fadeAlpha);
        glBegin(GL_QUADS);
        glVertex2i(0,0);glVertex2i(800,0);glVertex2i(800,600);glVertex2i(0,600);
        glEnd();
        glDisable(GL_BLEND);
    }

    // flash overlay
    if(flashAlpha>0){
        glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        glColor4f(1,1,1,flashAlpha);
        glBegin(GL_QUADS);
        glVertex2i(0,0);glVertex2i(800,0);glVertex2i(800,600);glVertex2i(0,600);
        glEnd();
        glDisable(GL_BLEND);
    }
}

// ════════════════════════════════════════════════════════════════
//  UPDATE
// ════════════════════════════════════════════════════════════════
void scene1_update(int){
    if(ended) return;
    gTimer++; phTimer++;
    float t=gTimer*0.016f;

    galaxyAngle+=0.018f;   // very slow rotation for constellation
    moonScale=1.0f+sinf(t*0.9f)*0.018f;   // gentle breathing

    auto nextPhase=[&]{ phase=(Phase)((int)phase+1); phTimer=0; };
    auto lerp=[](float a,float b,float s){ return a+(b-a)*s; };

    // ── PH_INTRO (5s) ────────────────────────────────────────
    if(phase==PH_INTRO){
        fadeAlpha-=0.006f; if(fadeAlpha<0)fadeAlpha=0;
        nebulaAlpha+=0.005f; if(nebulaAlpha>1)nebulaAlpha=1;
        starFace=exprHappy();
        starY=300.0f+sinf(t*1.5f)*5.0f;
        if(phTimer>180) nextPhase();
    }

    // ── PH_BORED (10s) ───────────────────────────────────────
    else if(phase==PH_BORED){
        starFace=exprBored();
        // translation: wander to waypoints
        float dx=wpX[wpIdx]-starX, dy=wpY[wpIdx]-starY;
        if(sqrtf(dx*dx+dy*dy)>5.0f){ starX+=dx*0.010f; starY+=dy*0.010f; }
        else wpIdx=(wpIdx+1)%5;

        starAngle=sinf(t*0.7f)*10.0f;   // gentle drift rotation
        starShear=sinf(t*1.2f)*0.07f;   // sighing shear
        if(phTimer>220) nextPhase();
    }

    // ── PH_APPROACH (8s) ─────────────────────────────────────
    else if(phase==PH_APPROACH){
        starX=lerp(starX,285.0f,0.018f);
        starY=lerp(starY,368.0f,0.018f);
        starAngle=lerp(starAngle,0.0f,0.05f);
        starShear=lerp(starShear,0.0f,0.05f);
        starFace=exprNeutral();
        float p=1.0f+sinf(t*2.0f)*0.03f;
        starSX=p; starSY=p;
        if(phTimer>240) nextPhase();
    }

    // ── PH_STAR_TALK (8s) ────────────────────────────────────
    else if(phase==PH_STAR_TALK){
        starFace=exprExcited();
        starY=368.0f+sinf(t*4.0f)*3.0f;
        starShear=sinf(t*8.5f)*0.16f;      // mouth shear: talking
        float p=1.0f+sinf(t*5.0f)*0.04f;
        starSX=p; starSY=p;
        if(phTimer>300){ starShear=0; nextPhase(); }
    }

    // ── PH_MOON_TALK (11s) ───────────────────────────────────
    else if(phase==PH_MOON_TALK){
        starFace=exprNeutral();
        starShear=0;
        float nod=1.0f+sinf(t*2.2f)*0.025f;
        starSX=nod; starSY=nod;
        moonShear=sinf(t*5.0f)*0.24f;      // moon mouth shear
        if(phTimer>420){ moonShear=0; nextPhase(); }
    }

    // ── PH_DIAMOND (8s) ──────────────────────────────────────
    else if(phase==PH_DIAMOND){
        diaVisible=true;
        if(diaScale<1.0f) diaScale+=0.025f;   // S — grows
        diaAngle+=3.8f;                        // R — spins
        diaX=lerp(diaX,starX+8.0f,0.030f);    // T — flies to star
        diaY=lerp(diaY,starY+58.0f,0.030f);   // T

        float dist=sqrtf((diaX-starX)*(diaX-starX)+(diaY-starY)*(diaY-starY));
        if(dist<80){
            starFace=exprExcited();
            float g=1.0f+(80-dist)/80.0f*0.18f;
            starSX=lerp(starSX,g,0.05f);
            starSY=lerp(starSY,g,0.05f);
        }
        moonShear=0;
        if(phTimer>240) nextPhase();
    }

    // ── PH_GOODBYE (6s) ──────────────────────────────────────
    else if(phase==PH_GOODBYE){
        starFace=exprHappy();
        diaAngle+=2.0f;   // follow-through: diamond keeps spinning

        float wave=sinf(t*4.5f);
        starX=lerp(starX,370.0f+wave*38.0f,0.10f);
        starY=lerp(starY,345.0f,0.02f);
        // reflection: negative scaleX = y-axis mirror
        starSX=(wave<0)?-1.08f:1.08f;
        starSY=1.0f;
        starAngle=wave*14.0f;

        if(phTimer>200){ starFace=exprDetermined(); starSX=1;starSY=1;starAngle=0; }
        if(phTimer>220) nextPhase();
    }

    // ── PH_BREAK (2s = 120 frames) ───────────────────────────
    // Diamond shatters into 3 pieces, each flies outward
    else if(phase==PH_BREAK){
        // Initialise pieces on first frame
        if(!breakStarted){
            breakStarted=true;
            // Pieces burst OUTWARD and UPWARD first, then arc DOWN due to gravity
            // In gluOrtho2D: positive vy = up, negative vy = down
            // Initial positive vy gives the upward burst; gravity pulls them back down
            // piece 0 — bursts upper-left, arcs down-left
            pieces[0]={diaX,diaY, -4.0f, 5.0f, diaAngle,    -5.0f, 0.45f,0.78f,1.0f, true};
            // piece 1 — bursts upper-right, arcs down-right
            pieces[1]={diaX,diaY,  4.5f, 4.0f, diaAngle+45,  6.0f, 0.28f,0.60f,0.95f,true};
            // piece 2 — shoots straight up, comes straight back down
            pieces[2]={diaX,diaY,  0.3f, 7.0f, diaAngle-30,  4.5f, 0.70f,0.90f,1.0f, true};
            diaVisible=false;
        }

        // Update each shard: translate + rotate + strong gravity arc
        for(auto& p:pieces){
            if(!p.active) continue;
            p.vy  -= 0.35f;      // strong gravity — clear downward arc
            p.x   += p.vx;
            p.y   += p.vy;
            p.angle += p.va;     // rotation matrix
            if(p.y < -60 || p.y > 660 || p.x < -60 || p.x > 860)
                p.active=false;
        }

        // Star reacts — scared as diamond breaks
        starFace=exprScared();
        starSX=lerp(starSX,1.0f,0.05f);
        starSY=lerp(starSY,1.0f,0.05f);

        if(phTimer>110) nextPhase();
    }

    // ── PH_FALL (2s = 120 frames) ────────────────────────────
    else if(phase==PH_FALL){
        if(phTimer==1){
            // Anticipation: squash before leap
            starSX=1.55f; starSY=0.50f;
            // Negative VY = falling DOWN (Y=0 is bottom in gluOrtho2D)
            fallVX=0.5f; fallVY=-1.0f; fallGrav=0;
        }
        if(phTimer<10){
            starFace=exprDetermined();
        } else {
            // Variable gravity — builds each frame (not linear stepping)
            fallGrav+=0.22f;
            fallVY  -=fallGrav*0.10f;   // VY becomes more negative = falls faster
            starX   +=fallVX;
            starY   +=fallVY;            // Y decreasing = moving toward bottom
            starAngle+=5.0f;             // rotation matrix

            // Squash & stretch along fall direction
            float spd=fabsf(fallVY);
            starSY=1.0f/(1.0f+spd*0.018f);  // compress vertically
            starSX=1.0f+spd*0.018f;          // stretch horizontally

            starFace=(phTimer>20)?exprScared():exprDetermined();
        }

        // Flash when star exits bottom (Y<30) OR timer safety at 200 frames
        if((starY<30||phTimer>200) && flashAlpha<0.01f) flashAlpha=0.01f;
        if(flashAlpha>=0.01f){
            flashAlpha+=0.045f;
            if(flashAlpha>=1.0f && !ended){
                ended=true;
                triggerSceneEnd();
            }
        }
    }
}