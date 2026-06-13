#include <GL/glut.h>
#include "star.h"

int currentScene = 0;

// Forward declarations
void scene0_init(); void scene0_display(); void scene0_update(int);
void scene0_key(unsigned char key, int x, int y);
void scene1_init(); void scene1_display(); void scene1_update(int);
void scene2_init(); void scene2_display(); void scene2_update(int);
void scene3_init(); void scene3_display(); void scene3_update(int);
void scene4_init(); void scene4_display(); void scene4_update(int);
void scene5_init(); void scene5_display(); void scene5_update(int);
void scene6_init(); void scene6_display(); void scene6_update(int);
void scene6_key(unsigned char key, int x, int y);

// ── triggerSceneEnd ──────────────────────────────────────────
void triggerSceneEnd()
{
    int next = currentScene + 1;
    if(next > 6) next = 6;
    if(next == currentScene) return;
    currentScene = next;

    // Scenes 1-5 always use 800x600 logical space
    if(currentScene >= 1 && currentScene <= 5){
        glViewport(0, 0, glutGet(GLUT_WINDOW_WIDTH), glutGet(GLUT_WINDOW_HEIGHT));
        glMatrixMode(GL_PROJECTION);
        glLoadIdentity();
        gluOrtho2D(0, 800, 0, 600);
        glMatrixMode(GL_MODELVIEW);
        glLoadIdentity();
    }

    switch(currentScene){
        case 1: scene1_init(); break;
        case 2: scene2_init(); break;
        case 3: scene3_init(); break;
        case 4: scene4_init(); break;
        case 5: scene5_init(); break;
        case 6: scene6_init(); break;
    }
}

// ── reshape callback ─────────────────────────────────────────
void reshape(int w, int h)
{
    // Always stretch the viewport to fill the entire window
    glViewport(0, 0, w, h);

    // Scenes 1-5 use fixed 800x600 logical space stretched to fill screen
    // Scenes 0 and 6 set their own projection inside display()
    if(currentScene >= 1 && currentScene <= 5){
        glMatrixMode(GL_PROJECTION);
        glLoadIdentity();
        gluOrtho2D(0, 800, 0, 600);
        glMatrixMode(GL_MODELVIEW);
        glLoadIdentity();
    }
}

// ── display callback ─────────────────────────────────────────
void display()
{
    glClear(GL_COLOR_BUFFER_BIT);
    switch(currentScene){
        case 0: scene0_display(); break;
        case 1: scene1_display(); break;
        case 2: scene2_display(); break;
        case 3: scene3_display(); break;
        case 4: scene4_display(); break;
        case 5: scene5_display(); break;
        case 6: scene6_display(); break;
    }
    glutSwapBuffers();
}

// ── timer callback (60 fps) ──────────────────────────────────
void timer(int v)
{
    switch(currentScene){
        case 0: scene0_update(v); break;
        case 1: scene1_update(v); break;
        case 2: scene2_update(v); break;
        case 3: scene3_update(v); break;
        case 4: scene4_update(v); break;
        case 5: scene5_update(v); break;
        case 6: scene6_update(v); break;
    }
    glutPostRedisplay();
    glutTimerFunc(16, timer, v+1);
}

// ── keyboard ─────────────────────────────────────────────────
void keyboard(unsigned char key, int x, int y)
{
    if(currentScene == 0){ scene0_key(key,x,y); return; }
    if(currentScene == 6){ scene6_key(key,x,y); return; }
    if(key==' '||key=='n'||key=='N') triggerSceneEnd();
    // F key toggles fullscreen
    if(key=='f'||key=='F'){
        glutFullScreen();
    }
}

// ── entry point ──────────────────────────────────────────────
int main(int argc, char** argv)
{
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB);
    glutInitWindowSize(800, 600);
    glutCreateWindow("The Little Star's Journey");

    glClearColor(0.0f,0.0f,0.0f,1.0f);

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluOrtho2D(0, 800, 0, 600);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    scene0_init();
    glutDisplayFunc(display);
    glutReshapeFunc(reshape);
    glutKeyboardFunc(keyboard);
    glutTimerFunc(16, timer, 0);
    glutMainLoop();
    return 0;
}