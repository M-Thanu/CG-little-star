/*  scene5.cpp  —  "The Return"
    Duration : ~45s at 60fps (2700 frames)

    Story:
      Star enters from bottom, rises, orbits the moon once (happy).
      Star flies to each scattered fragment and ignites it.
      Once all fragments are lit — three small blue triangles
      appear at bottom-centre, sprinkle upward with sparkles,
      then convert into glowing stars one by one.
      Background shifts to full purple. Scene ends with flash.

    Phases  (frames @ 60fps)
    ────────────────────────
    PH_ENTER      0–  360   star rises, orbits moon (happy)          (6s)
    PH_SEEK       360–1560   star ignites all 6 fragments             (20s)
    PH_TRIANGLES  1560–2700  3 blue triangles sprinkle → become stars,
                             background turns purple, flash out       (19s)

    Lecture concepts used
    ─────────────────────
    Drawing   : Bresenham line (constellation lines, fragment spokes,
                moon rays, triangle outlines, sparkle rays, orbit trail)
                Midpoint circle 8-way (stars, halos, ignition ripples,
                moon craters, moon glow, converted triangle star halos,
                sparkle centres, background stars)
    Filling   : Scan-line GL_POLYGON (night sky gradient quads,
                constellation glow polygon, nebula puffs, moon disc,
                blue triangle fill, star body fill)
                Flood fill concept (nebula colour wash)
    Transform : Translation (star flight, fragment drift, sparkle
                particles, moon orbit path)
                Rotation (ignition burst rays, triangle spin,
                moon ray rotation, converted star rays, orbit angle)
                Composite T×R×S (moon orbit, ignition pop,
                triangle → star scale pop, sparkle shower)
                Scaling (star squash & stretch, fragment scale pop,
                triangle pulse, star breathe pulse)
    Clipping  : Sutherland-Hodgman polygon (constellation glow polygon
                clipped to viewport, nebula shapes at screen edges)
    Animation : Double buffer (fade-in / flash-out transitions)
                Anticipation (star pauses before ignition dash)
                Follow-through (sprinkle particles after triangle pop)
                Squash & stretch (ignition contact squash, moon orbit
                lean, triangle → star pop)
                Periodic motion (star twinkle, nebula pulse, moon glow,
                triangle spin, converted star ray spin)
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
enum Phase5 {
    PH_ENTER=0, PH_SEEK, PH_TRIANGLES
};
static Phase5 phase5  = PH_ENTER;
static int    phTimer = 0;
static int    gTimer  = 0;

// ════════════════════════════════════════════════════════════════
//  SUTHERLAND-HODGMAN  (constellation glow, nebula clips)
// ════════════════════════════════════════════════════════════════
struct Pt2 { float x,y; };

static std::vector<Pt2> clipEdge(const std::vector<Pt2>& poly,
    float ax,float ay,float bx,float by)
{
    std::vector<Pt2> out;
    if(poly.empty()) return out;
    int n=(int)poly.size();
    float nx=-(by-ay), ny=bx-ax;
    auto inside=[&](Pt2 p){ return nx*(p.x-ax)+ny*(p.y-ay)>=0; };
    auto intersect=[&](Pt2 a,Pt2 b)->Pt2{
        float dax=b.x-a.x,day=b.y-a.y,dcx=bx-ax,dcy=by-ay;
        float tv=((ax-a.x)*dcy-(ay-a.y)*dcx)/(dax*dcy-day*dcx);
        return {a.x+tv*dax,a.y+tv*day};
    };
    for(int i=0;i<n;i++){
        Pt2 cur=poly[i],prev=poly[(i+n-1)%n];
        bool ci=inside(cur),pi=inside(prev);
        if(ci){ if(!pi) out.push_back(intersect(prev,cur)); out.push_back(cur); }
        else if(pi) out.push_back(intersect(prev,cur));
    }
    return out;
}
static std::vector<Pt2> shClip(std::vector<Pt2> p){
    p=clipEdge(p,0,0,0,600);     p=clipEdge(p,0,600,800,600);
    p=clipEdge(p,800,600,800,0); p=clipEdge(p,800,0,0,0);
    return p;
}
static void drawPoly(const std::vector<Pt2>& p){
    if(p.size()<3) return;
    glBegin(GL_POLYGON); for(auto& v:p) glVertex2f(v.x,v.y); glEnd();
}

// ════════════════════════════════════════════════════════════════
//  HELPERS
// ════════════════════════════════════════════════════════════════
static float lerp(float a,float b,float t){ return a+(b-a)*t; }
static float clamp01(float v){ return v<0?0:v>1?1:v; }
static float easeOut(float t){ return 1.0f-(1.0f-t)*(1.0f-t); }

// ════════════════════════════════════════════════════════════════
//  NIGHT SKY  (scan-line fill quads)
//  darkMix=0 → near-black purple,  darkMix=1 → vivid purple
// ════════════════════════════════════════════════════════════════
static void drawNightSky(float purpleMix){
    float darkC[5][3]={
        {0.04f,0.01f,0.10f},
        {0.06f,0.01f,0.14f},
        {0.08f,0.02f,0.18f},
        {0.10f,0.02f,0.22f},
        {0.12f,0.03f,0.26f},
    };
    float purpC[5][3]={
        {0.25f,0.04f,0.50f},
        {0.32f,0.06f,0.58f},
        {0.40f,0.08f,0.66f},
        {0.48f,0.10f,0.72f},
        {0.55f,0.14f,0.78f},
    };
    for(int i=0;i<5;i++){
        int y0=i*120, y1=y0+120;
        float r=lerp(darkC[i][0],purpC[i][0],purpleMix);
        float g=lerp(darkC[i][1],purpC[i][1],purpleMix);
        float b=lerp(darkC[i][2],purpC[i][2],purpleMix);
        glColor3f(r,g,b);
        glBegin(GL_QUADS);
        glVertex2i(0,y0); glVertex2i(800,y0);
        glVertex2i(800,y1); glVertex2i(0,y1);
        glEnd();
    }
}

// ════════════════════════════════════════════════════════════════
//  BACKGROUND STAR FIELD  (Midpoint Circle — twinkle)
// ════════════════════════════════════════════════════════════════
struct BgStar { float x,y,r,phase; };
static BgStar bgStars[80];

static void initBgStars(){
    for(int i=0;i<80;i++){
        float fi=(float)i;
        bgStars[i]={
            50.0f+fabsf(sinf(fi*127.3f))*700.0f,
            30.0f+fabsf(cosf(fi*93.7f))*550.0f,
            0.8f+fabsf(sinf(fi*53.1f))*1.4f,
            fi*0.41f
        };
    }
}
static void drawBgStars(float t){
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    for(auto& s:bgStars){
        float tw=0.5f+0.5f*sinf(t*2.3f+s.phase);
        glColor4f(0.85f+0.15f*tw, 0.82f+0.10f*tw, 1.0f, 0.35f+0.50f*tw);
        drawCircle((int)s.x,(int)s.y,(int)(s.r*(0.7f+0.3f*tw)));
    }
    glDisable(GL_BLEND);
}

// ════════════════════════════════════════════════════════════════
//  NEBULA  (S-H clipped — flood fill concept)
// ════════════════════════════════════════════════════════════════
static void drawNebula(float t){
    float pulse=0.5f+0.5f*sinf(t*0.4f);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(0.30f,0.04f,0.45f, 0.09f+0.04f*pulse);
    std::vector<Pt2> neb1={{20,350},{120,300},{200,320},{180,430},{80,450},{10,420}};
    drawPoly(shClip(neb1));
    glColor4f(0.20f,0.06f,0.50f, 0.08f+0.03f*pulse);
    std::vector<Pt2> neb2={{600,200},{720,180},{790,250},{780,340},{660,360},{590,290}};
    drawPoly(shClip(neb2));
    glDisable(GL_BLEND);
}

// ════════════════════════════════════════════════════════════════
//  MOON
// ════════════════════════════════════════════════════════════════
static const float MOON_X=640.0f, MOON_Y=460.0f, MOON_R=42.0f;

static void drawMoon(float t){
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    float glow=0.5f+0.5f*sinf(t*0.8f);
    // Outer halos (Midpoint Circle 8-way)
    glColor4f(0.85f,0.82f,1.0f,0.07f+0.04f*glow);
    drawCircle((int)MOON_X,(int)MOON_Y,(int)(MOON_R*2.2f));
    glColor4f(0.90f,0.88f,1.0f,0.13f+0.06f*glow);
    drawCircle((int)MOON_X,(int)MOON_Y,(int)(MOON_R*1.6f));
    // Moon disc (scan-line fill)
    glColor3f(0.92f,0.90f,0.98f);
    fillCircle(MOON_X,MOON_Y,MOON_R);
    // Crescent shadow (offset filled disc — scan-line)
    glColor4f(0.10f,0.02f,0.22f,0.84f);
    fillCircle(MOON_X+16.0f,MOON_Y+6.0f,MOON_R*0.88f);
    // Craters (Midpoint Circle)
    glColor4f(0.75f,0.72f,0.86f,0.50f);
    drawCircle((int)(MOON_X-14),(int)(MOON_Y+8),  5);
    drawCircle((int)(MOON_X-6), (int)(MOON_Y-12), 3);
    drawCircle((int)(MOON_X-20),(int)(MOON_Y-4),  4);
    // Ray lines (Bresenham)
    glColor4f(0.88f,0.86f,1.0f,0.09f+0.05f*glow);
    for(int k=0;k<8;k++){
        float a=k*(PI/4.0f)+t*0.05f;
        drawLine((int)MOON_X,(int)MOON_Y,
                 (int)(MOON_X+cosf(a)*(MOON_R*2.4f)),
                 (int)(MOON_Y+sinf(a)*(MOON_R*2.4f)));
    }
    glDisable(GL_BLEND);
}

// ════════════════════════════════════════════════════════════════
//  CONSTELLATION  (7-star house shape)
//     6          apex
//    4  5        roof shoulders
//   0  2  1      base row
//       3        step
// ════════════════════════════════════════════════════════════════
static const float CX[7]={340,460,400,400,360,440,400};
static const float CY[7]={440,440,440,480,500,500,560};
static const int   CEDGE[][2]={{0,2},{2,1},{0,4},{1,5},{4,6},{5,6},{4,5},{2,3}};
static float constBright[7]={0};

static void drawConstellationGlow(float alpha){
    if(alpha<0.01f) return;
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    std::vector<Pt2> glow={
        {310,420},{470,420},{480,430},{470,510},{415,575},{385,575},{330,510},{320,430}
    };
    glColor4f(0.80f,0.85f,1.0f,alpha*0.18f); drawPoly(shClip(glow));
    std::vector<Pt2> glow2={
        {295,405},{485,405},{500,420},{490,520},{415,590},{385,590},{310,520},{300,420}
    };
    glColor4f(0.70f,0.75f,1.0f,alpha*0.10f); drawPoly(shClip(glow2));
    glDisable(GL_BLEND);
}

static void drawConstellation(float t){
    // Edges (Bresenham lines)
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    for(int e=0;e<8;e++){
        int a=CEDGE[e][0], b=CEDGE[e][1];
        float br=(constBright[a]+constBright[b])*0.5f;
        if(br<0.02f) continue;
        glColor4f(0.70f,0.75f,1.0f,br*0.75f);
        drawLine((int)CX[a],(int)CY[a],(int)CX[b],(int)CY[b]);
    }
    // Stars (Midpoint Circle 8-way + scan-line fill)
    for(int i=0;i<7;i++){
        float br=constBright[i]; if(br<0.02f) continue;
        float tw=0.85f+0.15f*sinf(t*3.5f+(float)i*1.1f);
        float rad=4.0f+br*7.0f*tw;
        glColor4f(0.60f,0.70f,1.0f,br*0.25f); drawCircle((int)CX[i],(int)CY[i],(int)(rad*2.2f));
        glColor4f(0.75f,0.82f,1.0f,br*0.40f); drawCircle((int)CX[i],(int)CY[i],(int)(rad*1.5f));
        glColor4f(0.90f,0.93f,1.0f,br);       fillCircle(CX[i],CY[i],rad);
        glColor4f(1.0f,1.0f,1.0f,br);         fillCircle(CX[i],CY[i],rad*0.45f);
        // 4-spoke rays (Bresenham, rotate slowly)
        glColor4f(1.0f,0.95f,0.70f,br*0.7f);
        for(int k=0;k<4;k++){
            float a=k*(PI/2.0f)+t*0.4f;
            drawLine((int)CX[i],(int)CY[i],
                     (int)(CX[i]+cosf(a)*rad*2.8f),(int)(CY[i]+sinf(a)*rad*2.8f));
        }
    }
    glDisable(GL_BLEND);
}

// ════════════════════════════════════════════════════════════════
//  FRAGMENTS  (6 dim shards drifting — star ignites each one)
// ════════════════════════════════════════════════════════════════
struct Fragment { float x,y,vx,vy,ignitePop; bool ignited,active; };
static Fragment frags[6];
static int currentFrag=0;

struct IgnRipple { float x,y,r,alpha; bool on; };
static IgnRipple ignRipples[6][4];

static void triggerIgnite(int idx){
    frags[idx].ignited=true; frags[idx].ignitePop=0.0f;
    for(int k=0;k<4;k++)
        ignRipples[idx][k]={frags[idx].x,frags[idx].y,
                            (float)(k*8+4), 0.90f-(float)k*0.15f, true};
    if(idx<7) constBright[idx]=1.0f;
}
static void updateIgnRipples(){
    for(int i=0;i<6;i++) for(int k=0;k<4;k++){
        auto& r=ignRipples[i][k]; if(!r.on) continue;
        r.r+=2.2f; r.alpha-=0.018f; if(r.alpha<=0) r.on=false;
    }
}
static void drawIgnRipples(){
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    for(int i=0;i<6;i++) for(int k=0;k<4;k++){
        auto& r=ignRipples[i][k]; if(!r.on) continue;
        glColor4f(1.0f,0.90f,0.40f,r.alpha);
        drawCircle((int)r.x,(int)r.y,(int)r.r);
    }
    glDisable(GL_BLEND);
}
static void drawFragment(int i,float t){
    auto& f=frags[i]; if(!f.active) return;
    float tw=0.7f+0.3f*sinf(t*2.8f+(float)i*2.1f);
    float pop=f.ignited?(0.8f+0.2f*sinf(f.ignitePop*PI)):1.0f;
    glPushMatrix();
    glTranslatef(f.x,f.y,0); glScalef(pop,pop,1);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    if(!f.ignited){
        glColor4f(0.45f,0.50f,0.65f,0.55f*tw); drawCircle(0,0,7);
        glColor4f(0.55f,0.60f,0.80f,0.70f*tw); fillCircle(0,0,4.5f);
        glColor4f(0.80f,0.85f,1.0f,0.85f*tw);  fillCircle(0,0,2.0f);
        glColor4f(0.60f,0.65f,0.90f,0.50f*tw);
        for(int k=0;k<6;k++){
            float a=k*(PI/3.0f)+t*0.3f;
            drawLine(0,0,(int)(cosf(a)*9),(int)(sinf(a)*9));
        }
    } else {
        glColor4f(1.0f,0.85f,0.20f,0.30f);  drawCircle(0,0,(int)(14*pop));
        glColor4f(1.0f,0.92f,0.40f,0.55f);  drawCircle(0,0,(int)(9*pop));
        glColor4f(1.0f,0.95f,0.70f,1.0f);   fillCircle(0,0,6.0f*pop);
        glColor4f(1.0f,1.0f,1.0f,1.0f);     fillCircle(0,0,2.5f*pop);
        glColor4f(1.0f,0.88f,0.30f,0.80f);
        for(int k=0;k<8;k++){
            float a=k*(PI/4.0f)+t*1.2f;
            drawLine(0,0,(int)(cosf(a)*14*pop),(int)(sinf(a)*14*pop));
        }
    }
    glDisable(GL_BLEND);
    glPopMatrix();
}

// ════════════════════════════════════════════════════════════════
//  BLUE TRIANGLES → STARS
//  Three triangles at bottom-centre; sprinkle upward then convert
// ════════════════════════════════════════════════════════════════
struct BlueTri {
    float x,y;           // current position
    float baseX,baseY;   // spawn position
    float angle,spin;    // rotation for triangle spin
    float alpha;         // opacity
    float starScale;     // 0→1 pop on conversion
    float riseOffset;    // vertical drift upward during sprinkle
    bool  born;
    bool  converted;
};
static BlueTri blueTris[3];

// Sprinkle particles shot from each triangle on spawn
struct SprinklePart {
    float x,y,vx,vy,life; bool on;
};
static SprinklePart sprinkles[3][20];  // 20 particles per triangle

static void spawnTriangle(int idx){
    auto& bt=blueTris[idx];
    bt.born=true; bt.alpha=0.0f; bt.riseOffset=0.0f;
    // Spawn sprinkle burst
    for(int k=0;k<20;k++){
        float a=(float)k/20.0f*2.0f*PI;
        float spd=1.2f+2.0f*fabsf(sinf(k*1.9f));
        sprinkles[idx][k]={bt.x,bt.y,
            cosf(a)*spd, sinf(a)*spd+1.5f,  // slight upward bias
            1.0f, true};
    }
}

static void updateSprinkles(){
    for(int i=0;i<3;i++) for(int k=0;k<20;k++){
        auto& sp=sprinkles[i][k]; if(!sp.on) continue;
        sp.x+=sp.vx; sp.y+=sp.vy;
        sp.vy+=0.04f;   // gentle gravity
        sp.vx*=0.97f;
        sp.life-=0.018f;
        if(sp.life<=0) sp.on=false;
    }
}
static void drawSprinkles(){
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    for(int i=0;i<3;i++) for(int k=0;k<20;k++){
        auto& sp=sprinkles[i][k]; if(!sp.on) continue;
        // 4-point sparkle (Bresenham lines)
        glPushMatrix();
        glTranslatef(sp.x,sp.y,0);  // T
        glColor4f(0.50f,0.85f,1.0f,sp.life);
        drawLine(-4,0,4,0); drawLine(0,-4,0,4);
        // Centre dot (Midpoint Circle)
        glColor4f(0.80f,0.95f,1.0f,sp.life);
        drawCircle(0,0,1);
        glPopMatrix();
    }
    glDisable(GL_BLEND);
}

static void drawBlueTris(float t){
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    for(auto& bt:blueTris){
        if(!bt.born) continue;
        float drawY=bt.y - bt.riseOffset;   // T — float upward
        glPushMatrix();
        glTranslatef(bt.x, drawY, 0);        // T — position
        glRotatef(bt.angle*180.0f/PI,0,0,1); // R — spin rotation

        if(!bt.converted){
            // Equilateral blue triangle (scan-line fill)
            float sz=11.0f+2.5f*sinf(t*2.5f+bt.angle);  // gentle size pulse
            glColor4f(0.25f,0.70f,1.0f,bt.alpha);
            glBegin(GL_TRIANGLES);
            glVertex2f(0,         sz);
            glVertex2f( sz*0.866f,-sz*0.5f);
            glVertex2f(-sz*0.866f,-sz*0.5f);
            glEnd();
            // Outline (Bresenham)
            glColor4f(0.55f,0.90f,1.0f,bt.alpha);
            drawLine(0,(int)sz,          (int)( sz*0.866f),(int)(-sz*0.5f));
            drawLine((int)( sz*0.866f),(int)(-sz*0.5f),
                     (int)(-sz*0.866f),(int)(-sz*0.5f));
            drawLine((int)(-sz*0.866f),(int)(-sz*0.5f), 0,(int)sz);
        } else {
            // Converted — glowing cyan-blue star (Composite T×R×S)
            float sc=bt.starScale;
            float pulse=sc*(0.88f+0.12f*sinf(t*3.5f+bt.angle));  // S — breathe
            // Halos (Midpoint Circle 8-way)
            glColor4f(0.35f,0.75f,1.0f,0.20f); drawCircle(0,0,(int)(18*pulse));
            glColor4f(0.55f,0.88f,1.0f,0.38f); drawCircle(0,0,(int)(12*pulse));
            // Star body (scan-line fill)
            glColor4f(0.80f,0.95f,1.0f,bt.alpha); fillCircle(0,0,7.0f*pulse);
            glColor4f(1.0f,1.0f,1.0f,bt.alpha);   fillCircle(0,0,2.8f*pulse);
            // 4 rotating cross rays (Bresenham — T×R)
            glColor4f(0.55f,0.88f,1.0f,0.75f*bt.alpha);
            for(int k=0;k<4;k++){
                float a=k*(PI/2.0f)+t*1.5f;
                drawLine(0,0,(int)(cosf(a)*14*pulse),(int)(sinf(a)*14*pulse));
            }
            // Diagonal rays (softer)
            glColor4f(0.40f,0.78f,1.0f,0.45f*bt.alpha);
            for(int k=0;k<4;k++){
                float a=k*(PI/2.0f)+PI/4.0f+t*1.5f;
                drawLine(0,0,(int)(cosf(a)*9*pulse),(int)(sinf(a)*9*pulse));
            }
        }
        glPopMatrix();
    }
    glDisable(GL_BLEND);
}

// ════════════════════════════════════════════════════════════════
//  FLASH OVERLAY  /  FADE-IN
// ════════════════════════════════════════════════════════════════
static float flashAlpha  =0.0f;
static float fadeInAlpha =1.0f;
static bool  ended       =false;

// ════════════════════════════════════════════════════════════════
//  STAR STATE
// ════════════════════════════════════════════════════════════════
static float   starX=400,starY=20;
static float   starSX=1,starSY=1;
static StarFace starFace;

// purple mix for background (0=dark, 1=vivid purple)
static float purpleMix=0.0f;

// ════════════════════════════════════════════════════════════════
//  INIT
// ════════════════════════════════════════════════════════════════
void scene5_init(){
    phase5=PH_ENTER; phTimer=0; gTimer=0;
    starX=400; starY=20; starSX=1.0f; starSY=1.0f;
    starFace=exprExcited();
    flashAlpha=0; fadeInAlpha=1.0f; ended=false;
    purpleMix=0.0f;

    initBgStars();

    for(int i=0;i<7;i++) constBright[i]=0.0f;

    // Fragment positions scattered in sky
    float fx[]={120,650, 80,700,200,600};
    float fy[]={480,520,320,300,220,250};
    float fvx[]={ 0.12f,-0.10f, 0.08f,-0.14f, 0.11f,-0.09f};
    float fvy[]={ 0.06f, 0.08f,-0.07f, 0.05f,-0.09f, 0.07f};
    for(int i=0;i<6;i++){
        frags[i]={fx[i],fy[i],fvx[i],fvy[i],0.0f,false,true};
        for(int k=0;k<4;k++) ignRipples[i][k].on=false;
    }
    currentFrag=0;

    // Blue triangles — spaced at bottom centre
    float bxs[3]={340,400,460};
    for(int i=0;i<3;i++){
        blueTris[i]={bxs[i],70.0f, bxs[i],70.0f,
                     (float)i*1.1f, 0.022f*(i%2==0?1:-1),
                     0.0f,0.0f,0.0f, false,false};
        for(int k=0;k<20;k++) sprinkles[i][k].on=false;
    }
}

// ════════════════════════════════════════════════════════════════
//  DISPLAY
// ════════════════════════════════════════════════════════════════
void scene5_display(){
    float t=gTimer*0.016f;

    drawNightSky(purpleMix);
    drawNebula(t);
    drawBgStars(t);
    drawMoon(t);

    float avgBr=0; for(int i=0;i<7;i++) avgBr+=constBright[i]; avgBr/=7.0f;
    drawConstellationGlow(avgBr);
    drawConstellation(t);

    for(int i=0;i<6;i++) drawFragment(i,t);
    drawIgnRipples();

    drawSprinkles();
    drawBlueTris(t);

    // Hero star
    glPushMatrix();
    glTranslatef(starX,starY,0);
    glScalef(starSX,starSY,1.0f);
    drawStarFace(starFace);
    glPopMatrix();

    // Flash overlay
    if(flashAlpha>0.001f){
        glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        glColor4f(1,1,1,flashAlpha);
        glBegin(GL_QUADS);
        glVertex2i(0,0);glVertex2i(800,0);glVertex2i(800,600);glVertex2i(0,600);
        glEnd();
        glDisable(GL_BLEND);
    }

    // Fade-in overlay (double buffer fade)
    if(fadeInAlpha>0.001f){
        glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        glColor4f(0,0,0,fadeInAlpha);
        glBegin(GL_QUADS);
        glVertex2i(0,0);glVertex2i(800,0);glVertex2i(800,600);glVertex2i(0,600);
        glEnd();
        glDisable(GL_BLEND);
    }
}

// ════════════════════════════════════════════════════════════════
//  UPDATE
// ════════════════════════════════════════════════════════════════
void scene5_update(int){
    if(ended) return;
    gTimer++; phTimer++;
    float t=gTimer*0.016f;

    auto nextPhase=[&]{ phase5=(Phase5)((int)phase5+1); phTimer=0; };

    // Fade in at scene start
    if(fadeInAlpha>0) fadeInAlpha=fmaxf(0.0f,fadeInAlpha-0.025f);

    // Drift fragments (Translation)
    for(int i=0;i<6;i++){
        if(!frags[i].active) continue;
        frags[i].x+=frags[i].vx; frags[i].y+=frags[i].vy;
        if(frags[i].x<40||frags[i].x>760) frags[i].vx*=-1;
        if(frags[i].y<160||frags[i].y>570) frags[i].vy*=-1;
        if(frags[i].ignited && frags[i].ignitePop<1.0f) frags[i].ignitePop+=0.04f;
    }

    // Constellation ambient dim glow builds when fragments ignited
    for(int i=0;i<7;i++){
        float tgt=frags[i%6].ignited ? 0.80f : 0.06f+0.04f*sinf(t*1.2f+(float)i);
        constBright[i]=lerp(constBright[i],tgt,0.02f);
    }

    updateIgnRipples();
    updateSprinkles();

    // Animate blue triangles (spin + fade in + rise + scale pop)
    for(auto& bt:blueTris){
        if(!bt.born) continue;
        bt.angle+=bt.spin;                              // R — spin
        bt.alpha=fminf(1.0f,bt.alpha+0.020f);          // fade in
        bt.riseOffset+=0.28f;                           // T — float upward
        if(bt.converted && bt.starScale<1.0f)
            bt.starScale=fminf(1.0f,bt.starScale+0.035f); // S — scale pop
    }

    // ── PH_ENTER ──────────────────────────────────────────────
    if(phase5==PH_ENTER){
        if(phTimer<=120){
            // Rise from bottom toward moon level (Translation)
            starY=lerp(starY,MOON_Y,0.05f);
            starX=lerp(starX,400.0f,0.03f);
            starFace=exprExcited();
            starSX=1.0f; starSY=1.0f;
        } else {
            // Orbit moon once — 240 frames = one full lap
            // Composite T×R: circle path around moon centre
            float frac=(phTimer-120)/240.0f;               // 0 → 1
            float ang =frac*2.0f*PI - PI/2.0f;             // R — orbit angle
            float dist=MOON_R+55.0f;
            starX=MOON_X+cosf(ang)*dist;                   // T (from orbit R)
            starY=MOON_Y+sinf(ang)*dist;
            float bob=sinf(t*5.0f)*0.03f;
            starSX=1.0f+bob; starSY=1.0f-bob;             // S — lean
            starFace=exprHappy();
        }
        if(phTimer>360) nextPhase();
    }

    // ── PH_SEEK ───────────────────────────────────────────────
    else if(phase5==PH_SEEK){
        // Find next un-ignited fragment
        while(currentFrag<6 && frags[currentFrag].ignited) currentFrag++;

        if(currentFrag>=6){
            nextPhase();
        } else {
            Fragment& f=frags[currentFrag];
            float dx=f.x-starX, dy=f.y-starY;
            float dist=sqrtf(dx*dx+dy*dy);

            if(dist<18.0f){
                // IGNITE — contact squash (Squash & Stretch)
                triggerIgnite(currentFrag);
                currentFrag++;
                starSX=1.6f; starSY=0.5f;
                starFace=exprExcited();
            } else {
                // Fly toward fragment (Translation lerp)
                float spd=0.055f+0.015f*easeOut(1.0f-dist/600.0f);
                starX=lerp(starX,f.x,spd);
                starY=lerp(starY,f.y,spd);
                // Stretch toward target (Squash & Stretch)
                float fa=atan2f(dy,dx);
                starSX=lerp(starSX,1.0f+fabsf(cosf(fa))*0.25f,0.12f);
                starSY=lerp(starSY,1.0f+fabsf(sinf(fa))*0.25f,0.12f);
                starFace=exprDetermined();
            }
        }
        // Recover squash
        starSX=lerp(starSX,1.0f,0.10f);
        starSY=lerp(starSY,1.0f,0.10f);
    }

    // ── PH_TRIANGLES ─────────────────────────────────────────
    else if(phase5==PH_TRIANGLES){
        // Star floats to centre and bobs happily
        starX=lerp(starX,400.0f,0.02f);
        starY=lerp(starY,300.0f,0.02f);
        float bob=sinf(t*2.8f)*0.03f;
        starSX=1.0f+bob; starSY=1.0f-bob;
        starFace=exprHappy();

        // Spawn triangles staggered (Translation — they start at base pos)
        if(phTimer==20)  spawnTriangle(0);
        if(phTimer==55)  spawnTriangle(1);
        if(phTimer==90)  spawnTriangle(2);

        // Convert triangles to stars staggered (scale pop — S transform)
        if(phTimer==220) { blueTris[0].converted=true; blueTris[0].starScale=0.05f; }
        if(phTimer==270) { blueTris[1].converted=true; blueTris[1].starScale=0.05f; }
        if(phTimer==320) { blueTris[2].converted=true; blueTris[2].starScale=0.05f; }

        // Background purple shift begins when first triangle converts
        if(phTimer>=220){
            float purpleT=clamp01((float)(phTimer-220)/300.0f);
            purpleMix=lerp(purpleMix,1.0f,0.012f);  // smooth shift to purple
        }

        // Flash out after all three are stars and purple is vivid
        if(phTimer>700 && flashAlpha<0.01f) flashAlpha=0.01f;
        if(flashAlpha>=0.01f){
            flashAlpha+=0.018f;
            if(flashAlpha>=1.0f && !ended){
                ended=true;
                triggerSceneEnd();
            }
        }
    }
}