/****************************************************************************
 * ==> Nebulus character (Cxxdroid + SDL3) ---------------------------------*
 ****************************************************************************
 * Description : Nebulus character                                          *
 * Developer   : Jean-Milost Reymond                                        *
 * Copyright   : 2017 - 2026, this file is part of the CompactStar Engine.  *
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
#include "SDK/CSR_Collision.h"
#include "SDK/CSR_Vertex.h"
#include "SDK/CSR_Model.h"
#include "SDK/CSR_Iqm.h"
#include "SDK/CSR_Renderer.h"
#include "SDK/CSR_Renderer_OpenGL.h"
#include "SDK/CSR_Scene.h"
#include "SDK/CSR_AI.h"
#include "SDK/CSR_DebugHelper.h"

// uncomment this line to show the skeleton
//#define SHOW_SKELETON

// resource files
#define IQM_FILE "Resources/Robot.iqm"

//----------------------------------------------------------------------------
const char g_VSTextured[] =
    "precision mediump float;"
    "attribute vec3 csr_aVertices;"
    "attribute vec4 csr_aColor;"
    "attribute vec2 csr_aTexCoord;"
    "uniform   mat4 csr_uProjection;"
    "uniform   mat4 csr_uView;"
    "uniform   mat4 csr_uModel;"
    "varying   vec4 csr_vColor;"
    "varying   vec2 csr_vTexCoord;"
    "void main(void)"
    "{"
    "    csr_vColor    = csr_aColor;"
    "    csr_vTexCoord = csr_aTexCoord;"
    "    gl_Position   = csr_uProjection * csr_uView * csr_uModel * vec4(csr_aVertices, 1.0);"
    "}";
//----------------------------------------------------------------------------
const char g_FSTextured[] =
    "precision mediump float;"
    "uniform sampler2D csr_sColorMap;"
    "varying lowp vec4 csr_vColor;"
    "varying      vec2 csr_vTexCoord;"
    "void main(void)"
    "{"
    "    gl_FragColor = csr_vColor * texture2D(csr_sColorMap, csr_vTexCoord);"
    "}";
//------------------------------------------------------------------------------
const char g_VSLine[] =
    "precision mediump float;"
    "attribute    vec3 csr_aVertices;"
    "attribute    vec4 csr_aColor;"
    "uniform      mat4 csr_uProjection;"
    "uniform      mat4 csr_uView;"
    "uniform      mat4 csr_uModel;"
    "varying lowp vec4 csr_vColor;"
    "void main(void)"
    "{"
    "    csr_vColor  = csr_aColor;"
    "    gl_Position = csr_uProjection * csr_uView * csr_uModel * vec4(csr_aVertices, 1.0);"
    "}";
//------------------------------------------------------------------------------
const char g_FSLine[] =
    "precision mediump float;"
    "varying lowp vec4 csr_vColor;"
    "void main(void)"
    "{"
    "    gl_FragColor = csr_vColor;"
    "}";
//------------------------------------------------------------------------------
CSR_Scene*        g_pScene       = 0;
CSR_OpenGLShader* g_pShader      = 0;
CSR_OpenGLShader* g_pLineShader  = 0;
CSR_IQM*          g_pModel       = 0;
CSR_SceneContext  g_SceneContext;
CSR_Matrix4       g_Matrix;
float             g_AnimCounter  = 0.0f;
size_t            g_AnimMaxFrame = 60;
float             g_Angle        = 0.0f;
CSR_OpenGLID      g_ID[4];
//---------------------------------------------------------------------------
CSR_PixelBuffer* OnLoadTexture(const char* pTextureName)
{
    size_t nameLen;
    char*  pFileName;

    nameLen   = strlen(pTextureName);
    pFileName = (char*)malloc(10 + nameLen + 1);
    strcpy(pFileName,                    "Resources/");
    strcpy(pFileName + 10,               pTextureName);
    strcpy(pFileName + 10 + nameLen - 3, "bmp");

    CSR_PixelBuffer* pBuffer = csrPixelBufferFromBitmapFile(pFileName);
    free(pFileName);

    return pBuffer;
}
//---------------------------------------------------------------------------
void OnApplySkin(size_t index, const CSR_Skin* pSkin, int* pCanRelease)
{
    size_t id;

    if (!pSkin || !pSkin->m_Texture.m_pFileName)
        return;

    if (strcmp(pSkin->m_Texture.m_pFileName, "gray-4x4.png") == 0)
        id = 0;
    else
    if (strcmp(pSkin->m_Texture.m_pFileName, "light-blue-4x4.png") == 0)
        id = 1;
    else
    if (strcmp(pSkin->m_Texture.m_pFileName, "light-gray-4x4.png") == 0)
        id = 2;
    else
        id = 3;

    g_ID[id].m_pKey     = (void*)(&pSkin->m_Texture);
    g_ID[id].m_ID       = csrOpenGLTextureFromPixelBuffer(pSkin->m_Texture.m_pBuffer);
    g_ID[id].m_UseCount = 1;

    if (pCanRelease)
        *pCanRelease = 1;
}
//---------------------------------------------------------------------------
void* OnGetID(const void* pKey)
{
    size_t       id;
    CSR_Texture* pTexture;

    pTexture = (CSR_Texture*)pKey;

    if (!pTexture || !pTexture->m_pFileName)
        return 0;

    if (strcmp(pTexture->m_pFileName, "gray-4x4.png") == 0)
        id = 0;
    else
    if (strcmp(pTexture->m_pFileName, "light-blue-4x4.png") == 0)
        id = 1;
    else
    if (strcmp(pTexture->m_pFileName, "light-gray-4x4.png") == 0)
        id = 2;
    else
        id = 3;

    return &g_ID[id];
}
//---------------------------------------------------------------------------
void OnDeleteTexture(const CSR_Texture* pTexture)
{
    size_t id;

    if (!pTexture || !pTexture->m_pFileName)
        return;

    if (strcmp(pTexture->m_pFileName, "gray-4x4.png") == 0)
        id = 0;
    else
    if (strcmp(pTexture->m_pFileName, "light-blue-4x4.png") == 0)
        id = 1;
    else
    if (strcmp(pTexture->m_pFileName, "light-gray-4x4.png") == 0)
        id = 2;
    else
        id = 3;

    if (g_ID[id].m_UseCount)
        --g_ID[id].m_UseCount;

    if (g_ID[id].m_UseCount)
        return;

    if (g_ID[id].m_ID != M_CSR_Error_Code)
    {
        glDeleteTextures(1, (GLuint*)(&g_ID[id].m_ID));
        g_ID[id].m_ID = M_CSR_Error_Code;
    }
}
//---------------------------------------------------------------------------
void* OnGetShader(const void* pModel, CSR_EModelType type)
{
    csrShaderEnable(g_pShader);
    return g_pShader;
}
//---------------------------------------------------------------------------
void OnGetIQMIndex(const CSR_IQM* pIQM, size_t* pAnimSetIndex, size_t* pFrameIndex)
{
    *pAnimSetIndex = 0;
    *pFrameIndex   = ((size_t)g_AnimCounter) % g_AnimMaxFrame;
}
//---------------------------------------------------------------------------
void BuildCharMatrix(CSR_Matrix4* pMatrix)
{
    CSR_Vector3 axis;
    CSR_Vector3 factor;
    CSR_Matrix4 rotateXMatrix;
    CSR_Matrix4 rotateYMatrix;
    CSR_Matrix4 scaleMatrix;
    CSR_Matrix4 intermediateMatrix;

    csrMat4Identity(pMatrix);

    axis.m_X = 1.0f;
    axis.m_Y = 0.0f;
    axis.m_Z = 0.0f;
    csrMat4Rotate(-((float)M_PI / 2.0f), &axis, &rotateXMatrix);

    axis.m_X = 0.0f;
    axis.m_Y = 1.0f;
    axis.m_Z = 0.0f;
    csrMat4Rotate((float)(-M_PI / 4.0f) + g_Angle, &axis, &rotateYMatrix);

    factor.m_X = 0.05f;
    factor.m_Y = 0.05f;
    factor.m_Z = 0.05f;
    csrMat4Scale(&factor, &scaleMatrix);

    csrMat4Multiply(&scaleMatrix,        &rotateXMatrix, &intermediateMatrix);
    csrMat4Multiply(&intermediateMatrix, &rotateYMatrix, pMatrix);

    pMatrix->m_Table[3][0] =  0.0f;
    pMatrix->m_Table[3][1] =  0.0f;
    pMatrix->m_Table[3][2] = -0.5f;
}
//------------------------------------------------------------------------------
void CreateViewport(float w, float h)
{
    const float zNear  = 0.1f;
    const float zFar   = 100.0f;
    const float fov    = 45.0f;
    const float aspect = w / h;

    csrMat4Perspective(fov, aspect, zNear, zFar, &g_pScene->m_ProjectionMatrix);

    csrShaderEnable(g_pShader);

    GLint projectionSlot = glGetUniformLocation(g_pShader->m_ProgramID, "csr_uProjection");
    glUniformMatrix4fv(projectionSlot, 1, 0, &g_pScene->m_ProjectionMatrix.m_Table[0][0]);

    #ifdef SHOW_SKELETON
        csrShaderEnable(g_pLineShader);

        projectionSlot = glGetUniformLocation(g_pLineShader->m_ProgramID, "csr_uProjection");
        glUniformMatrix4fv(projectionSlot, 1, 0, &g_pScene->m_ProjectionMatrix.m_Table[0][0]);
    #endif
}
//------------------------------------------------------------------------------
void on_GLES2_Init(int view_w, int view_h)
{
    CSR_VertexFormat  vertexFormat;
    CSR_VertexCulling vertexCulling;
    CSR_Material      material;
    size_t            i;

    for (i = 0; i < 4; ++i)
        csrOpenGLIDInit(&g_ID[i]);

    g_pScene = csrSceneCreate();

    g_pScene->m_Color.m_R = 0.08f;
    g_pScene->m_Color.m_G = 0.12f;
    g_pScene->m_Color.m_B = 0.17f;
    g_pScene->m_Color.m_A = 1.0f;

    csrMat4Identity(&g_pScene->m_ViewMatrix);

    csrSceneContextInit(&g_SceneContext);
    g_SceneContext.m_fOnGetShader   = OnGetShader;
    g_SceneContext.m_fOnGetIQMIndex = OnGetIQMIndex;
    g_SceneContext.m_fOnGetID       = OnGetID;

    #ifdef SHOW_SKELETON
        g_pLineShader = csrOpenGLShaderLoadFromStr(&g_VSLine[0],
                                                    sizeof(g_VSLine),
                                                   &g_FSLine[0],
                                                    sizeof(g_FSLine),
                                                    0,
                                                    0);

        if (!g_pLineShader)
        {
            printf("FAILED to compile line shader\n");
            return;
        }

        csrShaderEnable(g_pLineShader);

        g_pLineShader->m_VertexSlot = glGetAttribLocation(g_pLineShader->m_ProgramID, "csr_aVertices");
        g_pLineShader->m_ColorSlot  = glGetAttribLocation(g_pLineShader->m_ProgramID, "csr_aColor");
    #endif

    g_pShader = csrOpenGLShaderLoadFromStr(&g_VSTextured[0],
                                            sizeof(g_VSTextured),
                                           &g_FSTextured[0],
                                            sizeof(g_FSTextured),
                                            0,
                                            0);

    if (!g_pShader)
    {
        printf("FAILED to compile shader\n");
        return;
    }

    csrShaderEnable(g_pShader);

    g_pShader->m_VertexSlot   = glGetAttribLocation (g_pShader->m_ProgramID, "csr_aVertices");
    g_pShader->m_ColorSlot    = glGetAttribLocation (g_pShader->m_ProgramID, "csr_aColor");
    g_pShader->m_TexCoordSlot = glGetAttribLocation (g_pShader->m_ProgramID, "csr_aTexCoord");
    g_pShader->m_TextureSlot  = glGetUniformLocation(g_pShader->m_ProgramID, "csr_sColorMap");

    if (g_pShader->m_TextureSlot >= 0)
        glUniform1i(g_pShader->m_TextureSlot, 0);

    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glDepthFunc(GL_LEQUAL);
    glDepthRangef(0.0f, 1.0f);

    BuildCharMatrix(&g_Matrix);

    vertexFormat.m_HasNormal         = 0;
    vertexFormat.m_HasTexCoords      = 1;
    vertexFormat.m_HasPerVertexColor = 1;

    vertexCulling.m_Face = CSR_CF_CCW;
    vertexCulling.m_Type = CSR_CT_None;

    material.m_Color       = 0xFFFFFFFF;
    material.m_Transparent = 0;
    material.m_Wireframe   = 0;

    g_pModel = csrIQMOpen(IQM_FILE,
                         &vertexFormat,
                         &vertexCulling,
                         &material,
                          0,
                          0,
                          0,
                          OnLoadTexture,
                          OnApplySkin,
                          OnDeleteTexture);

    csrSceneAddIQM(g_pScene, g_pModel, 0, 0);
    csrSceneAddModelMatrix(g_pScene, g_pModel, &g_Matrix);
}
//------------------------------------------------------------------------------
void on_GLES2_Final()
{
    csrSceneRelease(g_pScene, OnDeleteTexture);
    g_pScene = 0;

    csrOpenGLShaderRelease(g_pShader);
    g_pShader = 0;

    #ifdef SHOW_SKELETON
        csrOpenGLShaderRelease(g_pLineShader);
        g_pLineShader = 0;
    #endif
}
//------------------------------------------------------------------------------
void on_GLES2_Size(int view_w, int view_h)
{
    glViewport(0, 0, view_w, view_h);
    CreateViewport((float)view_w, (float)view_h);
}
//------------------------------------------------------------------------------
void on_GLES2_Update(float timeStep_sec)
{
    BuildCharMatrix(&g_Matrix);
    g_AnimCounter += timeStep_sec * 50.0f;
}
//------------------------------------------------------------------------------
void on_GLES2_Render()
{
    csrSceneDraw(g_pScene, &g_SceneContext);

    #ifdef SHOW_SKELETON
        csrShaderEnable(g_pLineShader);
        csrOpenGLShaderConnectViewMatrix(g_pLineShader, &g_pScene->m_ViewMatrix);

        GLint slot = glGetUniformLocation(g_pLineShader->m_ProgramID, "csr_uModel");
        glUniformMatrix4fv(slot, 1, 0, &g_Matrix.m_Table[0][0]);

        csrDebugDrawSkeletonIQM(g_pModel, g_pLineShader, 0, ((size_t)g_AnimCounter) % g_AnimMaxFrame);
    #endif
}
//------------------------------------------------------------------------------
void on_GLES2_TouchBegin(float x, float y)
{}
//------------------------------------------------------------------------------
void on_GLES2_TouchEnd(float x, float y)
{}
//------------------------------------------------------------------------------
void on_GLES2_TouchMove(float prev_x, float prev_y, float x, float y)
{
    g_Angle += (x - prev_x) * 0.001f;
}
//------------------------------------------------------------------------------
int main(int argc, char* argv[])
{
    // Point directly to the CompactStar Engine folder containing Resources/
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

    SDL_Window* window = SDL_CreateWindow("Nebulus Character", 1920, 1080, SDL_WINDOW_OPENGL | SDL_WINDOW_FULLSCREEN);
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
