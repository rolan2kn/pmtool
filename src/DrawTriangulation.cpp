//
// Created by rkindela on 08-04-19.
//

#include "DrawTriangulation.h"
#include <cmath>
#include "utils.h"


static const float NEAR_PLANE = 30.0f;
static const float NEAR_HALF_SIZE = 100.0f;     // for the shorter side of the window

DrawTriangulation::DrawTriangulation(int maxval, int wX, int wY, int _wZ)
: width(wX), height(wY), distance(300), xi (0), yi(0), wZ(_wZ), mode(RANDOM), pdg(maxval)
{
    triangulation = new Triangulation(maxval);

    triangulation->initData();
}

//**********************************************************************

void DrawTriangulation::setWindowSize(int w, int h)
{
    width = max(w, 1);      // a minimized window can report 0
    height = max(h, 1);
}

// The longer side of the window shows more of the plane instead of stretching the mesh.
// render() and windowToMesh() both use this, so clicks always match what is drawn.
void DrawTriangulation::getNearPlaneHalfSize(float& halfWidth, float& halfHeight) const
{
    float shorter = min(width, height);
    halfWidth = NEAR_HALF_SIZE * width / shorter;
    halfHeight = NEAR_HALF_SIZE * height / shorter;
}

/**
 * Converts a window pixel to the mesh point drawn there, undoing the projection and the camera
 * movement of render(). Returns false when the camera is so close that the mesh is not visible.
 */
bool DrawTriangulation::windowToMesh(int px, int py, int& x, int& y) const
{
    if (distance <= NEAR_PLANE)
        return false;

    float halfWidth, halfHeight;
    getNearPlaneHalfSize(halfWidth, halfHeight);

    // The visible area grows in proportion to the distance from the camera.
    float zoom = distance / NEAR_PLANE;
    float fromCenterX = 2.0f * px / width - 1;
    float fromCenterY = 1 - 2.0f * py / height;     // window y grows downward, mesh y grows upward

    x = lround(fromCenterX * halfWidth * zoom - xi);
    y = lround(fromCenterY * halfHeight * zoom - yi);
    return true;
}

void DrawTriangulation::render ()
{
    glPolygonMode(GL_FRONT, GL_POLYGON);
    glPolygonMode(GL_BACK, GL_POINT);
    glDisable( GL_DEPTH_TEST ) ;


    // Perspective instead of orthographic, so that moving the camera away works as zoom.

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity() ;

//    glViewport(0, 0, this->width, this->height) ;
//    glOrtho( -100.0f, 100.0f, -100.0f, +100.0f, 1.0, -1);
    float halfWidth, halfHeight;
    getNearPlaneHalfSize(halfWidth, halfHeight);
    glFrustum( -halfWidth, halfWidth, -halfHeight, halfHeight, NEAR_PLANE, wZ);


    // camera position
    glMatrixMode( GL_MODELVIEW ) ;
    glLoadIdentity() ;
    glTranslatef(xi, yi,  -this->distance); // move back, so the camera is outside the mesh

//    glRotatef(0,1,0,0);
//    glRotatef(0,0,1,0);

    glClearColor( 1.0, 1.0, 1.0, 1.0 ) ;
    glClear( GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT  ) ;
    // points go last so that the triangles do not cover them (the depth test is off)
    this->drawTriangles();
    this->drawPoints();

    glutSwapBuffers() ;


} // Practica::Redibujar

void DrawTriangulation::drawTriangles()
{

    glBegin(GL_TRIANGLES);

    int size = triangulation->getFacesCount();
    float r, g, b;

    for( unsigned long i = 0 ; i < size ; i++ )
    {
        Face* tri = triangulation->getFace(i);

        // The color is kept in the face, so it does not change every time the window is redrawn.
        if( !tri->color.wasAssigned)
        {
            r = pdg.randomInt(0, 255)/255.0f;
            g = pdg.randomInt(0, 255)/255.0f;
            b = pdg.randomInt(0, 255)/255.0f;
            tri->setColor(FaceColor(r, g, b));
        }
        else
        {
            r = tri->color.r;
            g = tri->color.g;
            b = tri->color.b;
        }

        glColor3f(r, g, b) ; // yellow

        vector<int>* idxs = tri->getVertexesIndices();
        int vsize = idxs->size();

        for( int j = 0 ; j < vsize ; j++ )
        {
            int pointidx = (*idxs)[j];
            POINT* v = PointRepository::instance()->getPoint(pointidx);
            glVertex3d(v->x,v->y,v->z);
        }
    }

    glEnd() ;


}

void DrawTriangulation::drawPoints()
{

    int size = PointRepository::instance()->getPointCount();
    int rad = 3;
    int angle = 30;
    int times = 360 / angle;

    for( unsigned long i = 0 ; i < size ; i++ ) {
        glBegin(GL_POLYGON);
            POINT *v = PointRepository::instance()->getPoint(i);
            glColor3f(1, 0, 0); // red

            // Each point is drawn as a 12-sided polygon: rotate its first corner 30 degrees at a time.
            POINT p(-rad, rad, 0);
            glVertex3d(v->x+p.x, v->y+p.y, v->z+p.z);

            for (int j = 0; j< times;j++) {

                float x = p.x * cos(toRadians(angle)) - p.y * sin(toRadians(angle));

                float y = p.x * sin(toRadians(angle)) + p.y * cos(toRadians(angle));

                glVertex3d(v->x+x, v->y+y, v->z+p.z);
                p.x  = x;
                p.y = y;
            }
        glEnd() ;
    }



}

void DrawTriangulation::keyboard (unsigned char key, int x, int y)
{
        switch (key)
        {
            case 'f':
                this->distance += 10;
                break;
            case 'p':
                this->addRandomPointToTriangulation();
                break;

            case 'n':
                this->distance -= 10;
                break;
                case 27: case 'q':
                exit(0);
        }
}

void DrawTriangulation::arrowKeys(int key, int x, int y)
{
    switch (key)
    {
        case GLUT_KEY_RIGHT:
            xi += 20.5;
            break;

        case GLUT_KEY_LEFT:
            xi -= 20.5;
            break;

        case GLUT_KEY_UP:
            yi += 20.5;
            break;

        case GLUT_KEY_DOWN:
            yi -= 20.5;
            break;
    }
}

void DrawTriangulation::setMode(DrawTriangulation::MODE _mode)
{
    this->mode = _mode;
}

void DrawTriangulation::addRandomPointToTriangulation()
{
    try
    {
        int last = PointRepository::instance()->getPointCount();
        POINT* newp = pdg.randomPoint(-pdg.getMaximum(), pdg.getMaximum());
        PointRepository::instance()->add(newp);
        triangulation->addPoint(last);
    }
    catch (exception& e)
    {
        cout<<endl<<e.what();
    }

}

void DrawTriangulation::addPointToTriangulation(int x, int y)
{
    if (!this->isManualMode())
        return;

    int last = PointRepository::instance()->getPointCount();
    POINT* newp = new POINT(x, y);
    PointRepository::instance()->add(newp);
    triangulation->addPoint(last);
}

// New points are appended after the super-triangle and any earlier point, so the insertion must
// start at "first" and not at 0. The same applies to the grid.
void DrawTriangulation::addPointCloudToTriangulation()
{
    int pointCount = pdg.randomInt(1, pdg.getMaximum());

    int first = PointRepository::instance()->getPointCount();
    pdg.randomPointCloud(pointCount);
    int last = PointRepository::instance()->getPointCount();
    for(int i = first; i < last; i++)
        triangulation->addPoint(i);
}

void DrawTriangulation::addPointGridToTriangulation()
{
    int degree = pdg.randomInt(5, pdg.getMaximum());

    int first = PointRepository::instance()->getPointCount();
    pdg.randomPointGrid(degree);

    int pointCount = PointRepository::instance()->getPointCount();
    for(int i = first; i < pointCount; i++)
        triangulation->addPoint(i);
}

void DrawTriangulation::reset()
{
    triangulation->reset();
    PointRepository::instance()->clear();
    triangulation->initData();
    mode = RANDOM;
}
