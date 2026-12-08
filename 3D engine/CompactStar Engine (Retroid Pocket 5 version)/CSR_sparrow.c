/****************************************************************************
 * ==> DirectX model demo (Cxxdroid + SDL3) --------------------------------*
 ****************************************************************************
 * Description : A DirectX model showing an animated sparrow                *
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
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <unistd.h>

// opengl es (Android NDK / Cxxdroid)
#include <GLES2/gl2.h>
#include <GLES2/gl2ext.h>

// SDL3
#include <SDL3/SDL.h>

// compactStar engine
#include "SDK/CSR_Common.h"
#include "SDK/CSR_Vertex.h"
#include "SDK/CSR_Model.h"
#include "SDK/CSR_X.h"
#include "SDK/CSR_Scene.h"
#include "SDK/CSR_Renderer.h"
#include "SDK/CSR_Renderer_OpenGL.h"

#define X_FILE "Resources/flying_sparrow.x"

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
CSR_OpenGLShader* g_pShader         = 0;
CSR_Scene*        g_pScene          = 0;
CSR_X*            g_pModel          = 0;
float             g_ScreenWidth     = 0.0f;
float             g_Angle           = 0.0f;
float             g_ElapsedTime     = 0.0f;
CSR_Matrix4       g_ModelMatrix;
CSR_SceneContext  g_SceneContext;
CSR_OpenGLID      g_ID[1];
//---------------------------------------------------------------------------
CSR_PixelBuffer* OnLoadTexture(const char* pTextureName)
{
    char* pFileName = (char*)malloc(10 + strlen(pTextureName) + 1);
    strcpy(pFileName,      "Resources/");
    strcpy(pFileName + 10, pTextureName);

    CSR_PixelBuffer* pBuffer = csrPixelBufferFromBitmapFile(pFileName);
    free(pFileName);

    return pBuffer;
}
//---------------------------------------------------------------------------
void OnGetXIndex(const CSR_X* pX, size_t* pAnimSetIndex, size_t* pFrameIndex)
{
    *pAnimSetIndex = 0;
    *pFrameIndex   = (*pFrameIndex + (size_t)(g_ElapsedTime * 10.0f)) % 11;
}
//---------------------------------------------------------------------------
void OnSceneBegin(const CSR_Scene* pScene, const CSR_SceneContext* pContext)
{
    csrDrawBegin(&pScene->m_Color);
}
//---------------------------------------------------------------------------
void OnSceneEnd(const CSR_Scene* pScene, const CSR_SceneContext* pContext)
{
    csrDrawEnd();
}
//---------------------------------------------------------------------------
void OnApplySkin(size_t index, const CSR_Skin* pSkin, int* pCanRelease)
{
    g_ID[0].m_pKey     = (void*)(&pSkin->m_Texture);
    g_ID[0].m_ID       = csrOpenGLTextureFromPixelBuffer(pSkin->m_Texture.m_pBuffer);
    g_ID[0].m_UseCount = 1;

    if (pCanRelease)
        *pCanRelease = 1;
}
//---------------------------------------------------------------------------
void* OnGetShader(const void* pModel, CSR_EModelType type)
{
    return g_pShader;
}
//---------------------------------------------------------------------------
void* OnGetID(const void* pKey)
{
    size_t i;

    for (i = 0; i < 1; ++i)
        if (pKey == g_ID[i].m_pKey)
            return &g_ID[i];

    return 0;
}
//---------------------------------------------------------------------------
void OnDeleteTexture(const CSR_Texture* pTexture)
{
    size_t i;

    for (i = 0; i < 1; ++i)
        if (pTexture == g_ID[i].m_pKey)
        {
            if (g_ID[i].m_UseCount)
                --g_ID[i].m_UseCount;

            if (g_ID[i].m_UseCount)
                return;

            if (g_ID[i].m_ID != M_CSR_Error_Code)
            {
                glDeleteTextures(1, (GLuint*)(&g_ID[i].m_ID));
                g_ID[i].m_ID = M_CSR_Error_Code;
            }

            return;
        }
}
//------------------------------------------------------------------------------
void CreateViewport(float w, float h)
{
    const float zNear  = 1.0f;
    const float zFar   = 100.0f;
    const float fov    = 45.0f;
    const float aspect = w / h;

    csrMat4Perspective(fov, aspect, zNear, zFar, &g_pScene->m_ProjectionMatrix);

    csrShaderEnable(g_pShader);

    GLint projectionUniform = glGetUniformLocation(g_pShader->m_ProgramID, "csr_uProjection");
    glUniformMatrix4fv(projectionUniform, 1, 0, &g_pScene->m_ProjectionMatrix.m_Table[0][0]);
}
//------------------------------------------------------------------------------
void on_GLES2_Init(int view_w, int view_h)
{
    CSR_VertexFormat  vf;
    CSR_VertexCulling vc;

    csrOpenGLIDInit(&g_ID[0]);

    g_pScene = csrSceneCreate();

    csrSceneContextInit(&g_SceneContext);
    g_SceneContext.m_fOnSceneBegin = OnSceneBegin;
    g_SceneContext.m_fOnSceneEnd   = OnSceneEnd;
    g_SceneContext.m_fOnGetShader  = OnGetShader;
    g_SceneContext.m_fOnGetID      = OnGetID;
    g_SceneContext.m_fOnGetXIndex  = OnGetXIndex;

    g_pScene->m_Color.m_R = 0.08f;
    g_pScene->m_Color.m_G = 0.12f;
    g_pScene->m_Color.m_B = 0.17f;
    g_pScene->m_Color.m_A = 1.0f;

    csrMat4Identity(&g_pScene->m_ProjectionMatrix);
    csrMat4Identity(&g_pScene->m_ViewMatrix);
    csrMat4Identity(&g_ModelMatrix);

    g_ScreenWidth = (float)view_w;

    g_pShader = csrOpenGLShaderLoadFromStr(&g_VSTextured[0],
                                            sizeof(g_VSTextured),
                                           &g_FSTextured[0],
                                            sizeof(g_FSTextured),
                                            0,
                                            0);
    csrShaderEnable(g_pShader);

    g_pShader->m_VertexSlot   = glGetAttribLocation (g_pShader->m_ProgramID, "csr_aVertices");
    g_pShader->m_ColorSlot    = glGetAttribLocation (g_pShader->m_ProgramID, "csr_aColor");
    g_pShader->m_TexCoordSlot = glGetAttribLocation (g_pShader->m_ProgramID, "csr_aTexCoord");
    g_pShader->m_TextureSlot  = glGetUniformLocation(g_pShader->m_ProgramID, "csr_sColorMap");

    if (g_pShader->m_TextureSlot >= 0)
        glUniform1i(g_pShader->m_TextureSlot, 0);

    CreateViewport((float)view_w, (float)view_h);

    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glDepthFunc(GL_LEQUAL);
    glDepthRangef(0.0f, 1.0f);

    vf.m_HasNormal         = 0;
    vf.m_HasTexCoords      = 1;
    vf.m_HasPerVertexColor = 1;

    vc.m_Type = CSR_CT_Back;
    vc.m_Face = CSR_CF_CCW;

    g_pModel = csrXOpen(X_FILE, &vf, &vc, 0, 0, 0, 0, OnLoadTexture, OnApplySkin, OnDeleteTexture);

    csrSceneAddX(g_pScene, g_pModel, 0, 0);
    csrSceneAddModelMatrix(g_pScene, g_pModel, &g_ModelMatrix);

    CSR_Matrix4 rotMat;

    CSR_Vector3 axis;
    axis.m_X = 0.0f;
    axis.m_Y = 0.0f;
    axis.m_Z = 1.0f;

    csrMat4Rotate(0.0f, &axis, &rotMat);

    CSR_Matrix4 scaleMat;
    csrMat4Identity(&scaleMat);
    scaleMat.m_Table[0][0] = 0.1f;
    scaleMat.m_Table[1][1] = 0.1f;
    scaleMat.m_Table[2][2] = 0.1f;

    csrMat4Multiply(&scaleMat, &rotMat, &g_ModelMatrix);

    g_ElapsedTime = 0.0f;
}
//------------------------------------------------------------------------------
void on_GLES2_Final()
{
    csrSceneRelease(g_pScene, OnDeleteTexture);
    g_pScene = 0;

    csrOpenGLShaderRelease(g_pShader);
    g_pShader = 0;
}
//------------------------------------------------------------------------------
void on_GLES2_Size(int view_w, int view_h)
{
    g_ScreenWidth = (float)view_w;

    glViewport(0, 0, view_w, view_h);
    CreateViewport((float)view_w, (float)view_h);
}
//------------------------------------------------------------------------------
void on_GLES2_Update(float timeStep_sec)
{
    CSR_ArcBall arcball = {0};
    arcball.m_AngleX    = 0.0f;
    arcball.m_AngleY    = g_Angle;
    arcball.m_Radius    = 80.0f;
    csrSceneArcBallToMatrix(&arcball, &g_pScene->m_ViewMatrix);

    g_Angle = fmodf(g_Angle + timeStep_sec, (float)M_PI * 2.0f);

    g_ElapsedTime += timeStep_sec;
}
//------------------------------------------------------------------------------
void on_GLES2_Render()
{
    csrSceneDraw(g_pScene, &g_SceneContext);
}
//------------------------------------------------------------------------------
void on_GLES2_TouchBegin(float x, float y)
{}
//------------------------------------------------------------------------------
void on_GLES2_TouchEnd(float x, float y)
{}
//------------------------------------------------------------------------------
void on_GLES2_TouchMove(float prev_x, float prev_y, float x, float y)
{}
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

    SDL_Window* window = SDL_CreateWindow("DirectX Sparrow Demo", 1920, 1080, SDL_WINDOW_OPENGL | SDL_WINDOW_FULLSCREEN);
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
