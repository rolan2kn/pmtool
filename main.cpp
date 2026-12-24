#include <iostream>
#include "./src/TestCaseGenerator.h"
#include "./src/HalfEdgeTestCaseGenerator.h"
#include "./src/DrawTriangulation.h"
#include <GL/glut.h>


GLfloat xRotated, yRotated, zRotated;
GLdouble radius=1;
int ancho, alto;




void display(void);
void reshape(int x, int y);

DrawTriangulation* drawTriangulation = nullptr;

void display(void)
{
    drawTriangulation->render();
}

void reshape(int x, int y)
{
    ancho = x;
    alto = y;

    glViewport(0, 0, ancho, alto);

    // render() sets the projection, because it also depends on the camera
    drawTriangulation->setWindowSize(ancho, alto);
}

void keyboard (unsigned char key, int x, int y)
{
    drawTriangulation->keyboard(key, x, y);
//    cout<<endl<<"DISTANCE CHANGED: "<<drawTriangulation->getDistance();
    glutPostRedisplay();
}

void arrowKeys (int key, int x, int y)
{
    drawTriangulation->arrowKeys(key, x, y);
//    cout<<endl<<"CAMERA CHANGED: (xi="<<drawTriangulation->getXi()<<", yi="<<drawTriangulation->getYi()<<");";
    glutPostRedisplay();
}

void mouseControllerFunc(int button, int state, int x, int y)
{
    // x and y are window pixels, so they must be converted to mesh coordinates.
    // Clicks only add points in manual mode, to avoid adding them by accident.
     if (!drawTriangulation->isManualMode())
         return;


     if(state == GLUT_UP)
     {
         switch (button)
         {
             case GLUT_LEFT_BUTTON:
                 try {
//                     cout<<endl<<"SOLTE BOTON IZQUIERDO en x="<<x<<", y="<<y<<")";

                     int espX, espY;
                     if (!drawTriangulation->windowToMesh(x, y, espX, espY))
                         break;

                     char cadena [350];
                     sprintf (cadena, "Pantalla: %d, %d --- Espacio: %d, %d",x,y,espX,espY);
                     glutSetWindowTitle(cadena);
//                     cout<<endl<<"Pantalla: "<<x<<","<<y<<" --- Espacio: "<<espX<<","<<espY;
                     drawTriangulation->addPointToTriangulation(espX, espY);
                 }
                 catch(exception& e)
                 {
                     cout <<endl<<e.what();
                 }




                 glutPostRedisplay();
                 break;
             case GLUT_MIDDLE_BUTTON:
//                 cout<<endl<<"SOLTE BOTON DEL MEDIO en x="<<x<<", y="<<y<<")";
                 break;
             case GLUT_RIGHT_BUTTON:
//                 cout<<endl<<"SOLTE BOTON DERECHO en x="<<x<<", y="<<y<<")";
                 break;
         }
         glutPostRedisplay();
     }

}

/* Runs the option chosen in the right-click menu */

void menu_nivel_1(int identificador){

    switch( identificador){
        case 0:                 // add random point
            drawTriangulation->addRandomPointToTriangulation();
            glutPostRedisplay();
            break;
        case 1:                 // add point cloud
            drawTriangulation->addPointCloudToTriangulation();
            glutPostRedisplay();
            break;
        case 2:                 // add grid
            drawTriangulation->addPointGridToTriangulation();
            glutPostRedisplay();
            break;
        case 3:                 // set manual mode to use mouse
            drawTriangulation->setMode(DrawTriangulation::MANUAL);
            glutPostRedisplay();
            break;
        case 4:                 // reset
            drawTriangulation->reset();
            glutPostRedisplay();
            break;
        default:
            exit( -1 );
    }
}

void mouseMotionControllerFunc(GLsizei x, GLsizei y)
{
//    glutPostRedisplay();
}

int main(int argc, char **argv) {
    drawTriangulation = new DrawTriangulation(MAX_VALUE, 5000, 5000);

    glutInit(&argc, argv);
    glutInitWindowSize(5000,5000);
    glutInitWindowPosition (100, 100);
    glutCreateWindow("Delaunay Triangulation");

    int submenu = glutCreateMenu(menu_nivel_1);

    glutAddMenuEntry("Adicionar Punto Aleatorio", 0);
    glutAddMenuEntry("Adicionar Nube de Puntos Aleatorios", 1);
    glutAddMenuEntry("Adicionar Grilla", 2);
    glutAddMenuEntry("Modo Manual", 3);
    glutAddMenuEntry("Reset", 4);
    glutAddMenuEntry("Salir", 5);
    glutAttachMenu(GLUT_RIGHT_BUTTON);

    glutDisplayFunc(display);
    glutReshapeFunc(reshape);
    glutKeyboardFunc(keyboard);
    glutSpecialFunc(arrowKeys);
    glutMouseFunc( mouseControllerFunc);
    glutMotionFunc( mouseMotionControllerFunc);
    glutMainLoop();


//    HalfEdgeTestCaseGenerator testCaseGenerator("analysis_half.txt", 100, 100, 100);
//    testCaseGenerator.testALL();

    return 0;
}

