/*  scene2.cpp  —  "The Ocean World"
    Duration : ~60s at 60fps (3600 frames)

    Story: Star splashes in → sinks through surface waves → explores the
    ocean floor seeing corals, sea-grass, seahorses, batoid rays, goldfish,
    colourful fish → finds glowing clam → collects light fragment → rockets up

    Phases  (frames @ 60fps)
    ────────────────────────
    PH_SPLASH   0–200    splash entry, ripple rings, star sinks        (3.3s)
    PH_WAVES    200–500  star drifts through upper ocean, wave motion  (5s)
    PH_EXPLORE  500–1400 star moves right across ocean floor,
                         creatures appear in sequence                  (15s)
    PH_CLAM     1400–2100 star reaches clam, clam opens, fragment shown(12s)
    PH_COLLECT  2100–2700 fragment collected, orbits star              (10s)
    PH_RISE     2700–3600 star rockets upward, flash → scene 3        (15s)

    Lecture concepts used
    ─────────────────────
    Drawing   : Bresenham line (seagrass stems, fish outlines, coral branches)
                Midpoint circle 8-way (bubbles, ripple rings, coral tips)
    Filling   : Scan-line GL_POLYGON (ocean depth quads, fish bodies, clam,
                seahorse body, batoid shape)
                Flood fill concept (clam inner glow overlay)
                8-connected boundary fill concept (coral, irregular sea-grass)
    Transform : Translation (all creature movement, star drifting)
                Rotation (seahorse tail curl, batoid wing flap, star tumble)
                Scaling (ripple expand, jellyfish pulse, seagrass jiggle,
                         star squash on splash, excited eyes)
                Shear (seagrass sway — shear matrix applied per segment)
                Reflection (fish direction flip — negative scaleX)
                Composite T×R×S (star swimming)
    Clipping  : Sutherland-Hodgman polygon (fish bodies at viewport edge)
                Liang-Barsky line (bubble trail lines)
    Animation : Double buffer, Squash & stretch, Anticipation,
                Follow-through (clam closes after fragment taken),
                Periodic motion (wave bob, seagrass sway, creature swim loops)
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
    PH_SPLASH=0, PH_WAVES, PH_EXPLORE, PH_CLAM, PH_COLLECT, PH_RISE
};
static Phase phase   = PH_SPLASH;
static int   phTimer = 0;
static int   gTimer  = 0;

// ════════════════════════════════════════════════════════════════
//  LIANG-BARSKY  (bubble trail clipping)
// ════════════════════════════════════════════════════════════════
static bool liangBarsky(float x0,float y0,float x1,float y1,
                         float&cx0,float&cy0,float&cx1,float&cy1)
{
    float dx=x1-x0,dy=y1-y0;
    float p[4]={-dx,dx,-dy,dy}, q[4]={x0,800-x0,y0,600-y0};
    float t0=0,t1=1;
    for(int i=0;i<4;i++){
        if(fabsf(p[i])<1e-6f){ if(q[i]<0) return false; }
        else { float t=q[i]/p[i]; if(p[i]<0){if(t>t0)t0=t;}else{if(t<t1)t1=t;} }
        if(t0>t1) return false;
    }
    cx0=x0+t0*dx; cy0=y0+t0*dy; cx1=x0+t1*dx; cy1=y0+t1*dy;
    return true;
}

// ════════════════════════════════════════════════════════════════
//  SUTHERLAND-HODGMAN  (fish polygon clipping)
// ════════════════════════════════════════════════════════════════
struct Pt2 { float x,y; };
static std::vector<Pt2> clipEdge(const std::vector<Pt2>& poly,
    float ax,float ay,float bx,float by)
{
    std::vector<Pt2> out;
    if(poly.empty()) return out;
    int n=(int)poly.size();
    float nx=-(by-ay),ny=bx-ax;
    auto inside=[&](Pt2 p){ return nx*(p.x-ax)+ny*(p.y-ay)>=0; };
    auto intersect=[&](Pt2 a,Pt2 b)->Pt2{
        float dax=b.x-a.x,day=b.y-a.y,dcx=bx-ax,dcy=by-ay;
        float t=((ax-a.x)*dcy-(ay-a.y)*dcx)/(dax*dcy-day*dcx);
        return {a.x+t*dax,a.y+t*day};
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
    p=clipEdge(p,0,0,0,600); p=clipEdge(p,0,600,800,600);
    p=clipEdge(p,800,600,800,0); p=clipEdge(p,800,0,0,0);
    return p;
}
static void drawPoly(const std::vector<Pt2>& p){
    if(p.size()<3) return;
    glBegin(GL_POLYGON); for(auto& v:p) glVertex2f(v.x,v.y); glEnd();
}

// ════════════════════════════════════════════════════════════════
//  OCEAN BACKGROUND
// ════════════════════════════════════════════════════════════════
static void drawOceanBg(float t){
    // 5 depth layers — each slightly darker (scan-line fill quads)
    float layers[5][3]={
        {0.00f,0.32f,0.58f},   // surface
        {0.00f,0.22f,0.46f},
        {0.00f,0.16f,0.36f},
        {0.00f,0.10f,0.26f},
        {0.00f,0.06f,0.16f},   // deepest
    };
    for(int i=0;i<5;i++){
        int y0=i*100, y1=y0+100;
        glColor3f(layers[i][0],layers[i][1],layers[i][2]);
        glBegin(GL_QUADS);
        glVertex2i(0,600-y1); glVertex2i(800,600-y1);
        glVertex2i(800,600-y0); glVertex2i(0,600-y0);
        glEnd();
    }

    // Surface shimmer stripe
    glColor3f(0.10f,0.55f,0.80f);
    glBegin(GL_QUADS);
    glVertex2i(0,570); glVertex2i(800,570);
    glVertex2i(800,600); glVertex2i(0,600);
    glEnd();

    // Wave lines at surface (Bresenham) — periodic motion
    glColor3f(0.25f,0.65f,0.88f);
    for(int w=0;w<4;w++){
        int wy=575+w*5;
        float off=fmodf(t*40+w*30,50)-25;
        for(int x=0;x<800;x+=50){
            int wx=(int)(x+off);
            drawLine(wx,wy, wx+22,wy+2);
            drawLine(wx+22,wy+2, wx+35,wy);
        }
    }

    // Sandy floor — light sandy colour (NOT dark brown)
    glColor3f(0.78f,0.68f,0.48f);
    glBegin(GL_QUADS);
    glVertex2i(0,0); glVertex2i(800,0);
    glVertex2i(800,58); glVertex2i(0,58);
    glEnd();
    // Sand ripple texture — lighter top edge
    glColor3f(0.88f,0.80f,0.60f);
    glBegin(GL_QUADS);
    glVertex2i(0,52); glVertex2i(800,52);
    glVertex2i(800,58); glVertex2i(0,58);
    glEnd();
    // Sand grain dots (Midpoint Circle)
    glColor3f(0.68f,0.58f,0.38f);
    for(int x=15;x<800;x+=28) drawCircle(x,28,3);
    for(int x=28;x<800;x+=35) drawCircle(x,18,2);
    // sand ripple arcs
    glColor3f(0.82f,0.74f,0.54f);
    for(int x=0;x<800;x+=60){
        for(int i=1;i<=3;i++)
            drawLine(x,10+i*8, x+25,12+i*8);
    }
}

// ════════════════════════════════════════════════════════════════
//  SEAGRASS  (shear matrix sway)
// ════════════════════════════════════════════════════════════════
static void drawSeagrass(float bx,float by,float h,float shear,
                          float r,float g2,float b2){
    // Each segment: quad shifted by shear*heightFraction
    // Demonstrates shear transformation
    const int segs=7;
    float segH=h/segs;
    float px=bx,py=by;
    for(int i=1;i<=segs;i++){
        float ty=by+i*segH;
        // shear: x offset grows with height (more sway at top)
        float sh=shear*(float)i/segs;
        float tx=bx+sh*h;
        float w=5.0f-i*0.5f; if(w<1.5f)w=1.5f;

        // filled quad (scan-line fill)
        glColor3f(r,g2,b2);
        glBegin(GL_QUADS);
        glVertex2f(px-w,py); glVertex2f(px+w,py);
        glVertex2f(tx+w*0.7f,ty); glVertex2f(tx-w*0.7f,ty);
        glEnd();
        // Bresenham edge lines
        glColor3f(r*0.65f,g2*0.65f,b2*0.65f);
        drawLine((int)(px-w),(int)py,(int)(tx-w*0.7f),(int)ty);
        drawLine((int)(px+w),(int)py,(int)(tx+w*0.7f),(int)ty);
        px=tx; py=ty;
    }
    // tip (Midpoint Circle)
    glColor3f(r*1.15f>1?1:r*1.15f, g2*1.15f>1?1:g2*1.15f, b2);
    drawCircle((int)px,(int)py,4);
}

// ════════════════════════════════════════════════════════════════
//  CORAL
// ════════════════════════════════════════════════════════════════
static void drawCoral(float cx,float cy,float h,float r,float g2,float b2){
    for(int br=0;br<3;br++){
        float bx=cx+(br-1)*h*0.28f;
        float tipx=bx+(br-1)*h*0.18f, tipy=cy+h;
        // filled triangle branch (scan-line fill)
        glColor3f(r,g2,b2);
        glBegin(GL_TRIANGLES);
        glVertex2f(bx-7,cy); glVertex2f(bx+7,cy); glVertex2f(tipx,tipy);
        glEnd();
        // Bresenham outlines
        glColor3f(r*0.6f,g2*0.6f,b2*0.6f);
        drawLine((int)(bx-7),(int)cy,(int)tipx,(int)tipy);
        drawLine((int)(bx+7),(int)cy,(int)tipx,(int)tipy);
        // tip circle (Midpoint Circle — 8-way symmetry)
        glColor3f(r,g2*0.8f,b2*0.8f);
        drawCircle((int)tipx,(int)tipy,5);
        // small sub-branches
        glColor3f(r*0.85f,g2*0.85f,b2*0.85f);
        drawLine((int)(tipx-8),(int)(tipy-10),(int)tipx,(int)tipy);
        drawLine((int)(tipx+8),(int)(tipy-10),(int)tipx,(int)tipy);
    }
    // base stem (Bresenham)
    glColor3f(r*0.7f,g2*0.7f,b2*0.7f);
    drawLine((int)cx,(int)cy,(int)cx,(int)(cy+h*0.15f));
}

// ════════════════════════════════════════════════════════════════
//  SEAHORSE
// ════════════════════════════════════════════════════════════════
static void drawSeahorse(float cx,float cy,float t,float phase2){
    // Body: series of scaled ovals forming the curved torso
    // Tail curls via rotation matrix applied to each segment

    glPushMatrix();
    glTranslatef(cx,cy,0);

    // Head (ellipse — scan-line fill)
    glColor3f(0.95f,0.65f,0.15f);
    fillEllipse(0,38,10,12);
    // snout (Bresenham line)
    glColor3f(0.80f,0.55f,0.10f);
    drawLine(0,45,18,52);
    // eye (Midpoint Circle)
    glColor3f(0.05f,0.05f,0.05f);
    drawCircle(4,44,4);
    glColor3f(1,1,1); drawCircle(5,45,1);

    // Neck + crown spines
    glColor3f(0.90f,0.60f,0.12f);
    fillEllipse(0,28,8,14);
    glColor3f(0.70f,0.45f,0.08f);
    drawLine(0,38,-10,48); drawLine(0,38,-14,44); drawLine(0,38,-12,40);

    // Torso segments (scan-line fill, each slightly rotated)
    float tiltBase=sinf(t*1.8f+phase2)*6.0f;
    for(int i=0;i<5;i++){
        float sy=16.0f-i*5.5f;
        float sw=9.0f-i*0.8f;
        glColor3f(0.90f-i*0.04f, 0.58f-i*0.03f, 0.10f);
        fillEllipse(sinf(tiltBase*0.05f)*i,sy,sw,4.5f);
        // ridge spine on each segment (Bresenham)
        glColor3f(0.70f,0.45f,0.08f);
        drawLine((int)(sw+1),(int)sy-2,(int)(sw+6),(int)sy+1);
    }

    // Tail: curls using rotation matrix applied cumulatively
    float tailCurl=0.42f+sinf(t*2.2f+phase2)*0.08f; // curl oscillates
    float tx2=0,ty2=-14,tang=-90.0f;
    glColor3f(0.85f,0.55f,0.10f);
    for(int i=0;i<8;i++){
        float nx=tx2+cosf(tang*PI/180.0f)*7.0f;
        float ny=ty2+sinf(tang*PI/180.0f)*7.0f;
        float w=4.0f-i*0.35f; if(w<0.8f)w=0.8f;
        // each segment is a small oval
        glPushMatrix();
        glTranslatef((tx2+nx)*0.5f,(ty2+ny)*0.5f,0);
        glRotatef(tang,0,0,1);  // rotation matrix on tail segment
        fillEllipse(0,0,w,3.5f);
        glPopMatrix();
        drawLine((int)tx2,(int)ty2,(int)nx,(int)ny);
        tang+=tailCurl*18.0f;
        tx2=nx; ty2=ny;
    }

    // Dorsal fin (small triangle — scan-line fill)
    glColor3f(1.0f,0.75f,0.25f);
    glBegin(GL_TRIANGLES);
    glVertex2f(-8,22); glVertex2f(-16,16); glVertex2f(-6,14);
    glEnd();

    glPopMatrix();
}

// ════════════════════════════════════════════════════════════════
//  BATOID  (manta/stingray — wing flap via scaling)
// ════════════════════════════════════════════════════════════════
static void drawBatoid(float cx,float cy,float t,float ph,float flip){
    float wingFlap=0.25f*sinf(t*1.5f+ph);  // wing angle oscillates
    glPushMatrix();
    glTranslatef(cx,cy,0);
    glScalef(flip,1,1);  // reflection for direction (negative = faces left)

    // Left wing (rotation matrix for flap)
    glPushMatrix();
    glRotatef(-wingFlap*45.0f,0,0,1);  // rotation matrix — wing flap
    glColor3f(0.25f,0.35f,0.55f);
    glBegin(GL_POLYGON);
    glVertex2f(0,0); glVertex2f(-55,10); glVertex2f(-60,0);
    glVertex2f(-55,-8); glVertex2f(-20,-4);
    glEnd();
    glColor3f(0.18f,0.26f,0.42f);
    drawLine(0,0,-55,10); drawLine(-55,10,-60,0);
    drawLine(-60,0,-55,-8); drawLine(-55,-8,-20,-4);
    glPopMatrix();

    // Right wing
    glPushMatrix();
    glRotatef(wingFlap*45.0f,0,0,1);
    glColor3f(0.28f,0.38f,0.58f);
    glBegin(GL_POLYGON);
    glVertex2f(0,0); glVertex2f(55,10); glVertex2f(60,0);
    glVertex2f(55,-8); glVertex2f(20,-4);
    glEnd();
    glColor3f(0.18f,0.26f,0.42f);
    drawLine(0,0,55,10); drawLine(55,10,60,0);
    drawLine(60,0,55,-8); drawLine(55,-8,20,-4);
    glPopMatrix();

    // Body disc
    glColor3f(0.30f,0.40f,0.60f);
    fillEllipse(0,0,20,14);
    // Belly
    glColor3f(0.70f,0.72f,0.75f);
    fillEllipse(0,-2,12,8);
    // Eyes (Midpoint Circle)
    glColor3f(0.05f,0.05f,0.08f);
    drawCircle(-7,3,3); drawCircle(7,3,3);
    // Tail (Bresenham line)
    glColor3f(0.22f,0.30f,0.50f);
    drawLine(0,-12,0,-50); drawLine(0,-50,4,-65);

    glPopMatrix();
}

// ════════════════════════════════════════════════════════════════
//  GOLDFISH  (Sutherland-Hodgman clipped)
// ════════════════════════════════════════════════════════════════
static void drawGoldfish(float cx,float cy,float t,float ph,float flip){
    float tailWag=sinf(t*5.0f+ph)*12.0f;

    // Body — orange hexagon (S-H clipped)
    std::vector<Pt2> body={
        {cx+flip*-22, cy},
        {cx+flip*-11, cy+12},
        {cx+flip*11,  cy+12},
        {cx+flip*22,  cy},
        {cx+flip*11,  cy-12},
        {cx+flip*-11, cy-12}
    };
    auto clipped=shClip(body);
    glColor3f(1.0f,0.55f,0.05f); drawPoly(clipped);

    // Tail (Red)
    glColor3f(1.0f,0.10f,0.05f);
    glBegin(GL_TRIANGLES);
    glVertex2f(cx+flip*-22, cy+tailWag*0.4f);
    glVertex2f(cx+flip*-40, cy+17+tailWag);
    glVertex2f(cx+flip*-40, cy-17-tailWag);
    glEnd();

    // Top fin (Yellow)
    glColor3f(1.0f,0.88f,0.10f);
    glBegin(GL_TRIANGLES);
    glVertex2f(cx+flip*-5,  cy+12);
    glVertex2f(cx+flip*6,   cy+28);
    glVertex2f(cx+flip*12,  cy+12);
    glEnd();

    // Bottom fin (Yellow)
    glBegin(GL_TRIANGLES);
    glVertex2f(cx+flip*-5,  cy-12);
    glVertex2f(cx+flip*6,   cy-28);
    glVertex2f(cx+flip*12,  cy-12);
    glEnd();

    // Eye — white sclera + black pupil
    glColor3f(1.0f,1.0f,1.0f); drawCircle((int)(cx+flip*14),(int)(cy+3),5);
    glColor3f(0.0f,0.0f,0.0f); drawCircle((int)(cx+flip*15),(int)(cy+3),2);
}

// ════════════════════════════════════════════════════════════════
//  COLOURFUL TROPICAL FISH  (S-H clipped)
// ════════════════════════════════════════════════════════════════
struct TropFish {
    float x,y,vx,flip;
    float r,g2,b2;          // stripe 1
    float r2,g3,b3;         // stripe 2
    float ph;
};
static TropFish tropFish[4];

static void drawTropFish(const TropFish& f,float t){
    float tw=sinf(t*4.5f+f.ph)*10.0f;

    // Body — hexagon (S-H clipped)
    std::vector<Pt2> body={
        {f.x+f.flip*-20, f.y},
        {f.x+f.flip*-10, f.y+11},
        {f.x+f.flip*10,  f.y+11},
        {f.x+f.flip*20,  f.y},
        {f.x+f.flip*10,  f.y-11},
        {f.x+f.flip*-10, f.y-11}
    };
    auto cl=shClip(body);
    glColor3f(f.r,f.g2,f.b2); drawPoly(cl);

    // Stripes (Bresenham lines)
    glColor3f(f.r2,f.g3,f.b3);
    drawLine((int)(f.x+f.flip*5), (int)(f.y+11),
             (int)(f.x+f.flip*5), (int)(f.y-11));
    drawLine((int)(f.x+f.flip*-4),(int)(f.y+10),
             (int)(f.x+f.flip*-4),(int)(f.y-10));

    // Tail (stripe colour)
    glColor3f(f.r2,f.g3,f.b3);
    glBegin(GL_TRIANGLES);
    glVertex2f(f.x+f.flip*-20, f.y+tw*0.4f);
    glVertex2f(f.x+f.flip*-34, f.y+13+tw);
    glVertex2f(f.x+f.flip*-34, f.y-13-tw);
    glEnd();

    // Top fin (stripe colour)
    glBegin(GL_TRIANGLES);
    glVertex2f(f.x+f.flip*-4, f.y+11);
    glVertex2f(f.x+f.flip*6,  f.y+26);
    glVertex2f(f.x+f.flip*11, f.y+11);
    glEnd();

    // Bottom fin
    glBegin(GL_TRIANGLES);
    glVertex2f(f.x+f.flip*-4, f.y-11);
    glVertex2f(f.x+f.flip*6,  f.y-26);
    glVertex2f(f.x+f.flip*11, f.y-11);
    glEnd();

    // Eye — white sclera + black pupil
    glColor3f(1.0f,1.0f,1.0f); drawCircle((int)(f.x+f.flip*12),(int)(f.y+2),4);
    glColor3f(0.0f,0.0f,0.0f); drawCircle((int)(f.x+f.flip*13),(int)(f.y+2),2);
}

// ════════════════════════════════════════════════════════════════
//  BUBBLES  (Liang-Barsky clipped)
// ════════════════════════════════════════════════════════════════
struct Bubble { float x,startY,r,speed,ph; };
static Bubble bubbles[14];

static void drawBubbles(float t){
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    for(auto& b:bubbles){
        float by=fmodf(b.startY+t*b.speed*55.0f+b.ph*60.0f, 560.0f);
        float bx=b.x+sinf(t*1.8f+b.ph)*5.0f;
        // Liang-Barsky trail line clip
        float cx0,cy0,cx1,cy1;
        if(liangBarsky(bx,by-5,bx,by-22,cx0,cy0,cx1,cy1)){
            glColor4f(0.55f,0.82f,1.0f,0.30f);
            drawLine((int)cx0,(int)cy0,(int)cx1,(int)cy1);
        }
        glColor4f(0.60f,0.85f,1.0f,0.50f);
        drawCircle((int)bx,(int)by,(int)b.r);
        glColor4f(1,1,1,0.65f);
        drawCircle((int)(bx-b.r*0.28f),(int)(by+b.r*0.28f),1);
    }
    glDisable(GL_BLEND);
}

// ════════════════════════════════════════════════════════════════
//  RIPPLE RINGS  (splash)
// ════════════════════════════════════════════════════════════════
struct Ripple { float x,y,r,alpha; bool on; };
static Ripple ripples[6];

static void updateRipples(){
    for(auto& rp:ripples){
        if(!rp.on) continue;
        rp.r+=2.2f; rp.alpha-=0.012f;
        if(rp.alpha<=0) rp.on=false;
    }
}
static void drawRipples(){
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    for(auto& rp:ripples){
        if(!rp.on) continue;
        glColor4f(0.45f,0.75f,1.0f,rp.alpha);
        drawCircle((int)rp.x,(int)rp.y,(int)rp.r);
        drawCircle((int)rp.x,(int)rp.y,(int)(rp.r*0.65f));
    }
    glDisable(GL_BLEND);
}

// ════════════════════════════════════════════════════════════════
//  CLAM  (upper shell rotates open — rotation matrix)
// ════════════════════════════════════════════════════════════════
static float clamX=620,clamY=72,clamOpen=0;
static bool  clamGlow=false;

static void drawClam(){
    // Lower shell (scan-line fill)
    glColor3f(0.70f,0.62f,0.48f);
    glBegin(GL_POLYGON);
    glVertex2f(clamX-32,clamY);    glVertex2f(clamX+32,clamY);
    glVertex2f(clamX+30,clamY+14); glVertex2f(clamX,clamY+20);
    glVertex2f(clamX-30,clamY+14);
    glEnd();

    // Flood-fill glow concept: overlay lit ellipse inside shell
    if(clamOpen>0.25f){
        glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        glColor4f(0.85f,1.0f,0.40f,(clamOpen-0.25f)*0.9f);
        fillEllipse(clamX,clamY+10,24*(clamOpen-0.25f)*1.3f,
                    10*(clamOpen-0.25f)*1.3f);
        glDisable(GL_BLEND);
    }

    // Upper shell (rotation matrix — pivots at hinge)
    glPushMatrix();
    glTranslatef(clamX,clamY+16,0);
    glRotatef(-clamOpen*58.0f,0,0,1);  // rotation matrix
    glTranslatef(-clamX,-clamY-16,0);
    glColor3f(0.82f,0.72f,0.55f);
    glBegin(GL_POLYGON);
    glVertex2f(clamX-32,clamY+16); glVertex2f(clamX+32,clamY+16);
    glVertex2f(clamX+30,clamY+28); glVertex2f(clamX,clamY+35);
    glVertex2f(clamX-30,clamY+28);
    glEnd();
    // ridge lines (Bresenham)
    glColor3f(0.60f,0.52f,0.38f);
    drawLine((int)clamX,(int)(clamY+16),(int)clamX,(int)(clamY+35));
    drawLine((int)(clamX-16),(int)(clamY+18),(int)(clamX-12),(int)(clamY+33));
    drawLine((int)(clamX+16),(int)(clamY+18),(int)(clamX+12),(int)(clamY+33));
    glPopMatrix();

    // Fragment pearl (appears when open)
    if(clamOpen>0.45f){
        float vis=(clamOpen-0.45f)*2.0f; if(vis>1)vis=1;
        glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        glColor4f(0.92f,1.0f,0.50f,vis);
        fillCircle(clamX,clamY+16,9.0f*vis);
        glDisable(GL_BLEND);
    }
}

// ════════════════════════════════════════════════════════════════
//  LIGHT FRAGMENT  (orbiting star — composite T×R×S)
// ════════════════════════════════════════════════════════════════
static float fragAngle=0,fragAlpha=0,fragFlyT=0;
static bool  fragVis=false;

static void drawFragment(float sx,float sy){
    if(!fragVis) return;
    // Composite T (star pos) × R (orbit angle) × S (pulse)
    float pulse=0.82f+0.18f*sinf(gTimer*0.12f);
    float orbitFx=sx+cosf(fragAngle)*52.0f;
    float orbitFy=sy+sinf(fragAngle)*28.0f;

    // Fly-from-clam: smoothstep from clam opening to orbit position
    float fx,fy;
    if(fragFlyT<1.0f){
        float ease=fragFlyT*fragFlyT*(3.0f-2.0f*fragFlyT);
        fx=clamX+(orbitFx-clamX)*ease;
        fy=(clamY+16.0f)+(orbitFy-(clamY+16.0f))*ease;
    } else {
        fx=orbitFx; fy=orbitFy;
    }

    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    // orbit trail dots only once in full orbit
    if(fragFlyT>=1.0f){
        for(int i=1;i<=7;i++){
            float a=fragAngle-i*0.22f;
            float tx2=sx+cosf(a)*52.0f, ty2=sy+sinf(a)*28.0f;
            float cx0,cy0,cx1,cy1;
            if(liangBarsky(tx2-1,ty2,tx2+1,ty2+1,cx0,cy0,cx1,cy1)){
                glColor4f(0.30f,0.70f,1.0f,fragAlpha*(1.0f-i*0.12f));
                drawCircle((int)cx0,(int)cy0,2);
            }
        }
    }
    // Blue triangle fragment
    glColor4f(0.25f,0.65f,1.0f,fragAlpha);
    glPushMatrix();
    glTranslatef(fx,fy,0);
    glScalef(pulse,pulse,1);   // scaling — pulse
    glBegin(GL_TRIANGLES);
    glVertex2f(  0,  13);
    glVertex2f(-11,  -8);
    glVertex2f( 11,  -8);
    glEnd();
    glColor4f(0.10f,0.35f,0.80f,fragAlpha);
    drawLine(0,13,-11,-8); drawLine(-11,-8,11,-8); drawLine(11,-8,0,13);
    glPopMatrix();
    glDisable(GL_BLEND);
}

// ════════════════════════════════════════════════════════════════
//  JELLYFISH  (periodic pulse — scaling)
// ════════════════════════════════════════════════════════════════
struct Jelly { float x,y,ph,r,g2,b2; };
static Jelly jellies[2];

static void drawJelly(const Jelly& j,float t){
    float pulse=0.78f+0.22f*sinf(t*2.2f+j.ph);
    float bw=26*pulse,bh=18*pulse;
    glPushMatrix(); glTranslatef(j.x,j.y,0);
    glColor3f(j.r,j.g2,j.b2); fillEllipse(0,0,bw,bh);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(1,1,1,0.20f); fillEllipse(-4,4,bw*0.45f,bh*0.45f);
    glDisable(GL_BLEND);
    // outline (Bresenham)
    glColor3f(j.r*0.55f,j.g2*0.55f,j.b2*0.55f);
    for(int i=0;i<20;i++){
        float a0=2*PI*i/20,a1=2*PI*(i+1)/20;
        drawLine((int)(cosf(a0)*bw),(int)(sinf(a0)*bh),
                 (int)(cosf(a1)*bw),(int)(sinf(a1)*bh));
    }
    // tentacles (follow-through — lag behind bell)
    float lag=0.78f+0.22f*sinf(t*2.2f+j.ph-0.45f);
    glColor3f(j.r*0.65f,j.g2*0.65f,j.b2);
    for(int i=0;i<5;i++){
        float tx2=(i-2)*9.0f*lag, wave=sinf(t*3.0f+j.ph+i)*5.0f;
        drawLine((int)tx2,(int)(-bh),(int)(tx2+wave),(int)(-bh-24*lag));
    }
    glPopMatrix();
}

// ════════════════════════════════════════════════════════════════
//  STAR STATE
// ════════════════════════════════════════════════════════════════
static float starX=400,starY=550;
static float starSX=1,starSY=1,starAngle=0,starShear=0;
static StarFace starFace;
static float riseVY=0,riseAcc=0;
static float flashAlpha=0;
static bool  ended=false;

// ════════════════════════════════════════════════════════════════
//  INIT
// ════════════════════════════════════════════════════════════════
void scene2_init(){
    phase=PH_SPLASH; phTimer=0; gTimer=0;
    starX=400; starY=550;
    starSX=1.9f; starSY=0.35f;  // squashed from splash
    starAngle=0; starShear=0;
    starFace=exprScared();
    clamOpen=0; clamGlow=false;
    fragAngle=0; fragAlpha=0; fragVis=false; fragFlyT=0;
    flashAlpha=0; ended=false;
    riseVY=0; riseAcc=0;

    // Ripples at splash point (top of screen)
    for(int i=0;i<6;i++)
        ripples[i]={400,575,(float)(i*10+5),1.0f-(float)i*0.14f,true};

    // Bubbles
    float bxs[]={70,145,210,295,375,450,530,605,685,740,100,330,560,720};
    float bys[]={60,140,90,70,110,80,130,60,100,140,200,180,160,200};
    float brs[]={4,3,5,3,4,3,5,4,3,3,4,3,5,3};
    float bsp[]={1.1f,0.8f,1.4f,1.0f,0.7f,1.2f,0.9f,1.3f,0.8f,1.0f,1.1f,0.9f,1.2f,0.7f};
    float bph[]={0,.4,.9,1.3,1.8,2.2,2.7,.6,1.1,1.6,2.1,0.2f,1.4f,2.5f};
    for(int i=0;i<14;i++) bubbles[i]={bxs[i],bys[i],brs[i],bsp[i],bph[i]};

    // Tropical fish
    float tcols[4][6]={
        {0.95f,0.15f,0.15f, 1.0f,0.90f,0.10f},  // red/yellow (clownfish)
        {0.10f,0.50f,0.90f, 1.0f,1.00f,0.90f},  // blue/white
        {0.20f,0.80f,0.40f, 0.90f,0.95f,0.20f}, // green/yellow
        {0.80f,0.20f,0.70f, 1.0f,0.80f,0.90f},  // purple/pink
    };
    float tvs[]={1.4f,-1.2f,1.6f,-1.0f};
    float tys[]={240,310,190,360};
    float tflips[]={1,-1,1,-1};
    for(int i=0;i<4;i++){
        tropFish[i]={-80.0f+i*200.0f, tys[i], tvs[i], tflips[i],
                     tcols[i][0],tcols[i][1],tcols[i][2],
                     tcols[i][3],tcols[i][4],tcols[i][5],
                     (float)i*0.8f};
    }

    // Jellyfish
    jellies[0]={150,350,0.0f, 0.60f,0.35f,0.90f};
    jellies[1]={600,380,1.8f, 0.30f,0.68f,0.82f};
}

// ════════════════════════════════════════════════════════════════
//  DISPLAY
// ════════════════════════════════════════════════════════════════
void scene2_display(){
    float t=gTimer*0.016f;
    float shear=sinf(t*1.1f)*0.32f;  // global seagrass sway

    drawOceanBg(t);

    // Floor decorations (always visible from PH_EXPLORE onward)
    if(phase>=PH_EXPLORE || phase==PH_WAVES){
        // Corals
        drawCoral(110,58, 55,  0.90f,0.25f,0.35f);
        drawCoral(250,58, 48,  0.25f,0.65f,0.90f);
        drawCoral(420,58, 62,  0.90f,0.55f,0.18f);
        drawCoral(580,58, 50,  0.75f,0.22f,0.60f);
        drawCoral(740,58, 45,  0.30f,0.85f,0.55f);

        // Seagrass clusters (shear matrix)
        drawSeagrass(65, 58, 90, shear,   0.15f,0.68f,0.22f);
        drawSeagrass(155,58, 75, shear*0.9f,0.12f,0.60f,0.18f);
        drawSeagrass(330,58,100, shear*1.1f,0.18f,0.72f,0.25f);
        drawSeagrass(490,58, 82, shear*0.8f,0.14f,0.64f,0.20f);
        drawSeagrass(660,58, 95, shear*1.2f,0.16f,0.70f,0.24f);
        drawSeagrass(780,58, 70, shear,   0.12f,0.62f,0.19f);
    }

    // Clam (from PH_CLAM)
    if(phase>=PH_CLAM) drawClam();

    // Jellyfish
    for(auto& j:jellies) drawJelly(j,t);

    // Tropical fish (S-H clipped)
    for(auto& f:tropFish) drawTropFish(f,t);

    // Seahorses and batoids (appear during EXPLORE)
    if(phase>=PH_EXPLORE){
        float shTime=gTimer*0.016f;
        // Seahorse 1 — near floor left side
        drawSeahorse(180,130,shTime,0.0f);
        // Seahorse 2 — mid ocean right
        drawSeahorse(650,230,shTime,1.5f);
        // Batoid 1 — mid left, facing right
        drawBatoid(200,280,shTime,0.0f, 1.0f);
        // Batoid 2 — upper right, facing left
        drawBatoid(620,380,shTime,2.0f,-1.0f);
        // Goldfish 1
        drawGoldfish(350,200,shTime,0.5f, 1.0f);
        drawGoldfish(480,310,shTime,1.3f,-1.0f);
    }

    // Bubbles (L-B clipped)
    drawBubbles(t);

    // Ripples
    drawRipples();

    // Fragment
    drawFragment(starX,starY);

    // Main star
    glPushMatrix();
    glTranslatef(starX,starY,0);
    glRotatef(starAngle,0,0,1);
    glScalef(starSX,starSY,1.0f);
    if(starShear!=0){
        float m[16]={1,0,0,0,starShear,1,0,0,0,0,1,0,0,0,0,1};
        glMultMatrixf(m);
    }
    drawStarFace(starFace);
    glPopMatrix();

    // Flash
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
void scene2_update(int){
    if(ended) return;
    gTimer++; phTimer++;
    float t=gTimer*0.016f;

    auto nextPhase=[&]{ phase=(Phase)((int)phase+1); phTimer=0; };
    auto lerp=[](float a,float b,float s){ return a+(b-a)*s; };

    updateRipples();

    // Fish swim loops (translation + periodic reflection)
    for(auto& f:tropFish){
        f.x+=f.vx;
        if(f.x>870){  f.x=870; f.vx=-fabsf(f.vx); f.flip=-1; }
        if(f.x<-70){  f.x=-70; f.vx= fabsf(f.vx); f.flip= 1; }
        f.y+=sinf(t*1.2f+f.ph)*0.35f;
    }

    // Jellyfish drift
    for(auto& j:jellies){
        j.x+=sinf(t*0.4f+j.ph)*0.5f;
        j.y+=cosf(t*0.3f+j.ph)*0.3f;
        j.y=j.y<200?200:j.y>420?420:j.y;
    }

    // ── PH_SPLASH (0–200, 3.3s) ──────────────────────────────
    if(phase==PH_SPLASH){
        // Star sinks from surface (translation)
        starY=lerp(starY,460.0f,0.04f);
        // Squash from impact recovers (scaling)
        starSX=lerp(starSX,1.0f,0.05f);
        starSY=lerp(starSY,1.0f,0.05f);
        starFace=exprScared();
        if(phTimer>200) nextPhase();
    }

    // ── PH_WAVES (200–500, 5s) ───────────────────────────────
    // Star drifts in upper ocean, experiencing wave motion
    else if(phase==PH_WAVES){
        // Wave motion: bob up and down + slight horizontal drift (periodic)
        starY=430.0f+sinf(t*2.5f)*18.0f;
        starX=lerp(starX,380.0f,0.008f);
        // Slight rotation — tumbling in waves
        starAngle=sinf(t*2.0f)*12.0f;
        // Shear — body warps in current
        starShear=sinf(t*1.8f)*0.08f;
        starFace=(sinf(t*2.5f)>0.5f)?exprScared():exprSad();
        starSX=lerp(starSX,1.0f,0.05f);
        starSY=lerp(starSY,1.0f,0.05f);
        if(phTimer>300) nextPhase();
    }

    // ── PH_EXPLORE (500–1400, 15s) ───────────────────────────
    // Star swims left-to-right near floor, sees creatures
    else if(phase==PH_EXPLORE){
        // Star moves rightward (translation), staying near floor
        float tgt=100.0f+phTimer*0.45f;  // moves from 100 to ~640
        if(tgt>560) tgt=560;
        starX=lerp(starX,tgt,0.020f);

        // Descend to ocean floor level
        starY=lerp(starY,160.0f,0.012f);

        // Swimming motion — composite T×R×S
        starAngle=sinf(t*3.5f)*10.0f;  // rotation
        float pulse=1.0f+sinf(t*4.5f)*0.04f;
        starSX=pulse; starSY=pulse;     // scaling
        starShear=sinf(t*2.2f)*0.06f;  // shear

        // Expression changes as star sees different creatures
        if(phTimer<150)      starFace=exprSad();
        else if(phTimer<300) starFace=exprNeutral();
        else if(phTimer<500) starFace=exprExcited();  // sees seahorse
        else if(phTimer<700) starFace=exprExcited();  // sees batoid
        else                 starFace=exprHappy();

        if(phTimer>900) nextPhase();
    }

    // ── PH_CLAM (1400–2100, 12s) ─────────────────────────────
    else if(phase==PH_CLAM){
        // Star swims toward clam (translation, composite T×R×S)
        starX=lerp(starX,clamX-45.0f,0.015f);
        starY=lerp(starY,clamY+65.0f,0.015f);
        starAngle=sinf(t*2.8f)*8.0f;
        starShear=sinf(t*2.0f)*0.05f;
        float pulse=1.0f+sinf(t*3.5f)*0.03f;
        starSX=pulse; starSY=pulse;
        starFace=exprNeutral();

        // Clam opens when star is close (scaling on upper shell)
        float dist=sqrtf((starX-clamX)*(starX-clamX)+
                          (starY-clamY)*(starY-clamY));
        if(dist<110) clamOpen=lerp(clamOpen,1.0f,0.022f);
        if(clamOpen>0.3f) clamGlow=true;

        if(phTimer>700) nextPhase();
    }

    // ── PH_COLLECT ───────────────────────────────────────────
    else if(phase==PH_COLLECT){
        // Fragment flies out of clam to star, then orbits
        fragVis=true;
        fragFlyT+=0.022f; if(fragFlyT>1.0f) fragFlyT=1.0f;
        fragAlpha=lerp(fragAlpha,1.0f,0.05f);
        fragAngle+=0.045f;

        // Clam collapses once fragment has left
        float clamCloseRate=(fragFlyT>0.45f)?0.07f:0.005f;
        clamOpen=lerp(clamOpen,0.0f,clamCloseRate);

        starFace=(fragFlyT>0.7f)?exprExcited():exprNeutral();
        float grow=1.0f+sinf(t*4.5f)*0.07f*fragFlyT;
        starSX=grow; starSY=grow;
        starAngle=lerp(starAngle,0,0.06f);
        starShear=lerp(starShear,0,0.06f);

        // Star stays put — no leftward drift — rises from here
        if(fragFlyT>=1.0f && phTimer>80) nextPhase();
    }

    // ── PH_RISE (2700–3600, 15s) ─────────────────────────────
    else if(phase==PH_RISE){
        if(phTimer==1){
            // Anticipation: squash before launch
            starSX=1.6f; starSY=0.45f;
            riseVY=0; riseAcc=0;
            starFace=exprDetermined();
        }
        if(phTimer<12){
            // Hold squash (anticipation)
        } else {
            // Variable velocity — accelerates upward
            riseAcc+=0.14f;
            riseVY+=riseAcc*0.065f;
            starY+=riseVY;   // positive VY = moves UP

            // Squash & stretch — elongate vertically as speed builds
            starSY=1.0f+riseVY*0.022f;
            starSX=1.0f/starSY;
            starAngle=lerp(starAngle,0,0.08f);
            starFace=(phTimer>25)?exprExcited():exprDetermined();

            // Fragment keeps orbiting (follow-through)
            fragAngle+=0.055f;
        }

        // Flash when star exits top OR timer safety
        if((starY>570||phTimer>700) && flashAlpha<0.01f) flashAlpha=0.01f;
        if(flashAlpha>=0.01f){
            flashAlpha+=0.042f;
            if(flashAlpha>=1.0f && !ended){
                ended=true;
                triggerSceneEnd();
            }
        }
    }
}