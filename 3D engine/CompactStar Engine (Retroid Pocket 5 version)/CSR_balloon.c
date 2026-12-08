/****************************************************************************
 * ==> Balloon demo (Cxxdroid + SDL3) --------------------------------------*
 ****************************************************************************
 * Description : A demo showing how to load a model (a balloon) from a      *
 *               WaveFront file. Tap anywhere on the model to select a      *
 *               polygon, swipe to the left or right to rotate the model    *
 * Developer   : Jean-Milost Reymond                                        *
 * Copyright   : 2017 - 2022, this file is part of the CompactStar Engine.  *
 *               You are free to copy or redistribute this file, modify it, *
 *               or use it for your own projects, commercial or not. This   *
 *               file is provided "as is", WITHOUT ANY WARRANTY OF ANY      *
 *               KIND. THE DEVELOPER IS NOT RESPONSIBLE FOR ANY DAMAGE OF   *
 *               ANY KIND, ANY LOSS OF DATA, OR ANY LOSS OF PRODUCTIVITY    *
 *               TIME THAT MAY RESULT FROM THE USAGE OF THIS SOURCE CODE,   *
 *               DIRECTLY OR NOT.                                           *
 ****************************************************************************/

// std
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <stdio.h>
#include <unistd.h>

// opengl es (Android NDK / Cxxdroid)
#include <GLES2/gl2.h>
#include <GLES2/gl2ext.h>

// SDL3
#include <SDL3/SDL.h>

// compactStar engine
#include "SDK/CSR_Common.h"
#include "SDK/CSR_Geometry.h"
#include "SDK/CSR_Vertex.h"
#include "SDK/CSR_Model.h"
#include "SDK/CSR_Collision.h"
#include "SDK/CSR_Renderer.h"
#include "SDK/CSR_Renderer_OpenGL.h"
#include "SDK/CSR_Wavefront.h"

#define WAVEFRONT_FILE "Resources/balloon.obj"

//------------------------------------------------------------------------------
const char g_VSProgram[] = "precision mediump float;"
                           "attribute vec4 csr_aVertices;"
                           "attribute vec4 csr_aColor;"
                           "uniform   mat4 csr_uProjection;"
                           "uniform   mat4 csr_uModelview;"
                           "varying   vec4 csr_vColor;"
                           "void main(void)"
                           "{"
                           "    csr_vColor  = csr_aColor;"
                           "    gl_Position = csr_uProjection * csr_uModelview * csr_aVertices;"
                           "}";
//----------------------------------------------------------------------------
const char g_FSProgram[] = "precision mediump float;"
                           "varying lowp vec4 csr_vColor;"
                           "void main(void)"
                           "{"
                           "    gl_FragColor = csr_vColor;"
                           "}";
//------------------------------------------------------------------------------
CSR_OpenGLShader*  g_pShader              = 0;
CSR_Model*         g_pModel               = 0;
CSR_AABBNode*      g_pAABBRoot            = 0;
float              g_Radius               = 1.0f;
float              g_RayX                 = 2.0f;
float              g_RayY                 = 2.0f;
float              g_Angle                = 0.0f;
float              g_RotationSpeed        = 0.0f;
float              g_Time                 = 0.0f;
float              g_Interval             = 0.0f;
const unsigned int g_FPS                  = 15;
CSR_Rect           g_View;
CSR_Color          g_Background;
CSR_Matrix4        g_ProjectionMatrix;
CSR_Matrix4        g_ViewMatrix;
float              g_PolygonArray[21];
//------------------------------------------------------------------------------
void ApplyMatrix(float w, float h)
{
    const float zNear  =  1.0f;
    const float zFar   =  1000.0f;
    const float aspect =  w / h;
    const float left   = -aspect;
    const float right  =  aspect;
    const float top    =  1.0f;
    const float bottom = -1.0f;

    csrMat4Frustum(left, right, bottom, top, zNear, zFar, &g_ProjectionMatrix);

    GLint projectionUniform = glGetUniformLocation(g_pShader->m_ProgramID, "csr_uProjection");
    glUniformMatrix4fv(projectionUniform, 1, 0, &g_ProjectionMatrix.m_Table[0][0]);
}
//------------------------------------------------------------------------------
void on_GLES2_Init(int view_w, int view_h)
{
    CSR_VertexFormat vertexFormat;
    CSR_Material     material;

    g_Background.m_R = 0.0f;
    g_Background.m_G = 0.0f;
    g_Background.m_B = 0.0f;
    g_Background.m_A = 1.0f;

    g_View.m_Min.m_X = 0.0f;
    g_View.m_Min.m_Y = 0.0f;
    g_View.m_Max.m_X = (float)view_w;
    g_View.m_Max.m_Y = (float)view_h;

    csrMat4Identity(&g_ViewMatrix);

    g_pShader = csrOpenGLShaderLoadFromStr(&g_VSProgram[0],
                                            sizeof(g_VSProgram),
                                           &g_FSProgram[0],
                                            sizeof(g_FSProgram),
                                            0,
                                            0);

    csrShaderEnable(g_pShader);

    g_pShader->m_VertexSlot = glGetAttribLocation(g_pShader->m_ProgramID, "csr_aVertices");
    g_pShader->m_ColorSlot  = glGetAttribLocation(g_pShader->m_ProgramID, "csr_aColor");

    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glDepthFunc(GL_LEQUAL);
    glDepthRangef(0.0f, 1.0f);

    csrVertexFormatInit(&vertexFormat);
    vertexFormat.m_HasNormal         = 0;
    vertexFormat.m_HasTexCoords      = 0;
    vertexFormat.m_HasPerVertexColor = 0;

    csrMaterialInit(&material);
    material.m_Color       = 0xFFFF;
    material.m_Transparent = 0;

    g_pModel = csrWaveFrontOpen(WAVEFRONT_FILE, &vertexFormat, 0, &material, 0, 0, 0);

    if (g_pModel && g_pModel->m_MeshCount)
        g_pAABBRoot = csrAABBTreeFromMesh(&g_pModel->m_pMesh[0]);

    g_PolygonArray[3]  = 1.0f;
    g_PolygonArray[4]  = 0.0f;
    g_PolygonArray[5]  = 0.0f;
    g_PolygonArray[6]  = 1.0f;
    g_PolygonArray[10] = 0.8f;
    g_PolygonArray[11] = 0.0f;
    g_PolygonArray[12] = 0.2f;
    g_PolygonArray[13] = 1.0f;
    g_PolygonArray[17] = 1.0f;
    g_PolygonArray[18] = 0.12f;
    g_PolygonArray[19] = 0.2f;
    g_PolygonArray[20] = 1.0f;

    g_Interval = 1000.0f / (float)g_FPS;
}
//------------------------------------------------------------------------------
void on_GLES2_Final()
{
    csrAABBTreeNodeRelease(g_pAABBRoot);
    g_pAABBRoot = 0;

    csrModelRelease(g_pModel, 0);
    g_pModel = 0;

    csrOpenGLShaderRelease(g_pShader);
    g_pShader = 0;
}
//------------------------------------------------------------------------------
void on_GLES2_Size(int view_w, int view_h)
{
    g_View.m_Max.m_X = (float)view_w;
    g_View.m_Max.m_Y = (float)view_h;

    glViewport(0, 0, view_w, view_h);
    ApplyMatrix((float)view_w, (float)view_h);
}
//------------------------------------------------------------------------------
void on_GLES2_Update(float timeStep_sec)
{
    unsigned int frameCount = 0;

    g_Time += (timeStep_sec * 1000.0f);

    while (g_Time > g_Interval)
    {
        g_Time -= g_Interval;
        ++frameCount;
    }

    g_Angle += (g_RotationSpeed * (float)frameCount);

    while (g_Angle >= 6.28f)
        g_Angle -= 6.28f;
}
//------------------------------------------------------------------------------
void on_GLES2_Render()
{
    CSR_Polygon3Buffer polygons;
    CSR_Polygon3*      pPolygonsToDraw;
    CSR_Polygon3*      pNewPolygonsToDraw;
    unsigned           polygonsToDrawCount;
    unsigned           i;
    unsigned           j;
    float              determinant;
    float              angle;
    CSR_Vector3        t;
    CSR_Vector3        r;
    CSR_Vector3        factor;
    CSR_Vector3        rayPos;
    CSR_Vector3        rayDir;
    CSR_Vector3        rayDirN;
    CSR_Matrix4        translateMatrix;
    CSR_Matrix4        rotateMatrixX;
    CSR_Matrix4        rotateMatrixY;
    CSR_Matrix4        rotateMatrixZ;
    CSR_Matrix4        scaleMatrix;
    CSR_Matrix4        combinedMatrix1;
    CSR_Matrix4        combinedMatrix2;
    CSR_Matrix4        combinedMatrix3;
    CSR_Matrix4        modelViewMatrix;
    CSR_Matrix4        invModelMatrix;
    CSR_Ray3           ray;
    CSR_Figure3        rayFigure;
    CSR_Figure3        polygonFigure;
    CSR_Mesh           polygonMesh;
    CSR_VertexBuffer   polygonVB;
    GLint              modelviewUniform;

    csrDrawBegin(&g_Background);

    t.m_X =  0.0f;
    t.m_Y =  0.0f;
    t.m_Z = -2.0f;
    csrMat4Translate(&t, &translateMatrix);

    r.m_X  = 1.0f;
    r.m_Y  = 0.0f;
    r.m_Z  = 0.0f;
    angle  = 0.0f;
    csrMat4Rotate(angle, &r, &rotateMatrixX);

    r.m_X  = 0.0f;
    r.m_Y  = 1.0f;
    r.m_Z  = 0.0f;
    angle  = g_Angle;
    csrMat4Rotate(angle, &r, &rotateMatrixY);

    r.m_X  = 0.0f;
    r.m_Y  = 0.0f;
    r.m_Z  = 1.0f;
    angle  = 0.0f;
    csrMat4Rotate(angle, &r, &rotateMatrixZ);

    factor.m_X = 30.0f;
    factor.m_Y = 30.0f;
    factor.m_Z = 30.0f;
    csrMat4Scale(&factor, &scaleMatrix);

    csrMat4Multiply(&scaleMatrix,     &rotateMatrixX,   &combinedMatrix1);
    csrMat4Multiply(&combinedMatrix1, &rotateMatrixY,   &combinedMatrix2);
    csrMat4Multiply(&combinedMatrix2, &rotateMatrixZ,   &combinedMatrix3);
    csrMat4Multiply(&combinedMatrix3, &translateMatrix, &modelViewMatrix);

    modelviewUniform = glGetUniformLocation(g_pShader->m_ProgramID, "csr_uModelview");
    glUniformMatrix4fv(modelviewUniform, 1, 0, &modelViewMatrix.m_Table[0][0]);

    ray.m_Pos.m_X =  g_RayX;
    ray.m_Pos.m_Y =  g_RayY;
    ray.m_Pos.m_Z =  0.0f;
    ray.m_Dir.m_X =  g_RayX;
    ray.m_Dir.m_Y =  g_RayY;
    ray.m_Dir.m_Z = -1.0f;

    csrMat4Unproject(&g_ProjectionMatrix, &g_ViewMatrix, &ray);

    csrMat4Inverse(&modelViewMatrix, &invModelMatrix, &determinant);
    csrMat4ApplyToVector(&invModelMatrix, &ray.m_Pos, &rayPos);
    csrMat4ApplyToNormal(&invModelMatrix, &ray.m_Dir, &rayDir);
    csrVec3Normalize(&rayDir, &rayDirN);

    csrRay3FromPointDir(&rayPos, &rayDirN, &ray);
    csrAABBTreeResolve(&ray, g_pAABBRoot, 0, &polygons);

    rayFigure.m_Type    = CSR_F3_Ray;
    rayFigure.m_pFigure = &ray;

    pPolygonsToDraw     = 0;
    polygonsToDrawCount = 0;

    for (i = 0; i < polygons.m_Count; ++i)
    {
        polygonFigure.m_Type    = CSR_F3_Polygon;
        polygonFigure.m_pFigure = &polygons.m_pPolygon[i];

        if (csrIntersect3(&rayFigure, &polygonFigure, 0, 0, 0))
        {
            ++polygonsToDrawCount;
            pNewPolygonsToDraw = (CSR_Polygon3*)csrMemoryAlloc(pPolygonsToDraw,
                                                               sizeof(CSR_Polygon3),
                                                               polygonsToDrawCount);

            if (!pNewPolygonsToDraw)
            {
                free(pPolygonsToDraw);
                csrDrawEnd();
                return;
            }

            pPolygonsToDraw = pNewPolygonsToDraw;

            for (j = 0; j < 3; ++j)
                pPolygonsToDraw[polygonsToDrawCount - 1].m_Vertex[j] =
                        polygons.m_pPolygon[i].m_Vertex[j];
        }
    }

    if (polygons.m_Count)
        free(polygons.m_pPolygon);

    csrDrawModel(g_pModel, 0, g_pShader, 0, 0);

    glEnableVertexAttribArray(g_pShader->m_VertexSlot);
    glEnableVertexAttribArray(g_pShader->m_ColorSlot);

    csrSkinInit(&polygonMesh.m_Skin);
    polygonMesh.m_Time  = 0.0;
    polygonMesh.m_pVB   = &polygonVB;
    polygonMesh.m_Count = 1;

    polygonVB.m_Format.m_Type              = CSR_VT_Triangles;
    polygonVB.m_Format.m_HasNormal         = 0;
    polygonVB.m_Format.m_HasTexCoords      = 0;
    polygonVB.m_Format.m_HasPerVertexColor = 1;
    polygonVB.m_Format.m_Stride            = 7;
    polygonVB.m_Culling.m_Type             = CSR_CT_None;
    polygonVB.m_Culling.m_Face             = CSR_CF_CCW;
    polygonVB.m_Material.m_Color           = 0xFFFFFFFF;
    polygonVB.m_Material.m_Transparent     = 0;
    polygonVB.m_Time                       = 0.0;
    polygonVB.m_pData                      = g_PolygonArray;
    polygonVB.m_Count                      = sizeof(g_PolygonArray) / sizeof(float);

    for (i = 0; i < polygonsToDrawCount; ++i)
    {
        g_PolygonArray[0]  = pPolygonsToDraw[i].m_Vertex[0].m_X;
        g_PolygonArray[1]  = pPolygonsToDraw[i].m_Vertex[0].m_Y;
        g_PolygonArray[2]  = pPolygonsToDraw[i].m_Vertex[0].m_Z;

        g_PolygonArray[7]  = pPolygonsToDraw[i].m_Vertex[1].m_X;
        g_PolygonArray[8]  = pPolygonsToDraw[i].m_Vertex[1].m_Y;
        g_PolygonArray[9]  = pPolygonsToDraw[i].m_Vertex[1].m_Z;

        g_PolygonArray[14] = pPolygonsToDraw[i].m_Vertex[2].m_X;
        g_PolygonArray[15] = pPolygonsToDraw[i].m_Vertex[2].m_Y;
        g_PolygonArray[16] = pPolygonsToDraw[i].m_Vertex[2].m_Z;

        csrDrawMesh(&polygonMesh, g_pShader, 0, 0);
    }

    if (polygonsToDrawCount)
        free(pPolygonsToDraw);

    glDisableVertexAttribArray(g_pShader->m_VertexSlot);
    glDisableVertexAttribArray(g_pShader->m_ColorSlot);

    csrDrawEnd();
}
//------------------------------------------------------------------------------
void on_GLES2_TouchBegin(float x, float y)
{}
//------------------------------------------------------------------------------
void on_GLES2_TouchEnd(float x, float y)
{
    g_RayX = -1.0f + ((x * 2.0f) / g_View.m_Max.m_X);
    g_RayY =  1.0f - ((y * 2.0f) / g_View.m_Max.m_Y);
}
//------------------------------------------------------------------------------
void on_GLES2_TouchMove(float prev_x, float prev_y, float x, float y)
{
    g_RotationSpeed += (x - prev_x) * 0.001f;
}
//------------------------------------------------------------------------------
int main(int argc, char* argv[])
{
    chdir("/storage/emulated/0/Documents/Devel/CompactStar Engine");

    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS))
    {
        printf("SDL_Init Error: %s\n", SDL_GetError());
        return 1;
    }

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);

    SDL_Window* window = SDL_CreateWindow("Balloon Demo", 1920, 1080, SDL_WINDOW_OPENGL | SDL_WINDOW_FULLSCREEN);
    if (!window)
    {
        printf("SDL_CreateWindow Error: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }

    SDL_GLContext glContext = SDL_GL_CreateContext(window);
    if (!glContext)
    {
        printf("SDL_GL_CreateContext Error: %s\n", SDL_GetError());
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    int w = 0, h = 0;
    SDL_GetWindowSizeInPixels(window, &w, &h);

    on_GLES2_Init(w, h);
    on_GLES2_Size(w, h);

    int    running    = 1;
    Uint64 lastTime   = SDL_GetTicks();
    float  prevTouchX = 0.0f;
    float  prevTouchY = 0.0f;

    while (running)
    {
        SDL_Event event;
        while (SDL_PollEvent(&event))
        {
            switch (event.type)
            {
                case SDL_EVENT_QUIT:
                    running = 0;
                    break;

                case SDL_EVENT_WINDOW_RESIZED:
                    w = event.window.data1;
                    h = event.window.data2;
                    on_GLES2_Size(w, h);
                    break;

                case SDL_EVENT_FINGER_DOWN:
                    prevTouchX = event.tfinger.x * (float)w;
                    prevTouchY = event.tfinger.y * (float)h;
                    on_GLES2_TouchBegin(prevTouchX, prevTouchY);
                    break;

                case SDL_EVENT_FINGER_MOTION:
                {
                    float x = event.tfinger.x * (float)w;
                    float y = event.tfinger.y * (float)h;
                    on_GLES2_TouchMove(prevTouchX, prevTouchY, x, y);
                    prevTouchX = x;
                    prevTouchY = y;
                    break;
                }

                case SDL_EVENT_FINGER_UP:
                    on_GLES2_TouchEnd(event.tfinger.x * (float)w, event.tfinger.y * (float)h);
                    break;
            }
        }

        Uint64 now = SDL_GetTicks();
        float  dt  = (float)(now - lastTime) / 1000.0f;
        lastTime   = now;

        if (dt > 0.1f)
            dt = 0.1f;

        on_GLES2_Update(dt);
        on_GLES2_Render();
        SDL_GL_SwapWindow(window);
    }

    on_GLES2_Final();

    SDL_GL_DestroyContext(glContext);
    SDL_DestroyWindow(window);
    SDL_Quit();

    return 0;
}
//------------------------------------------------------------------------------
