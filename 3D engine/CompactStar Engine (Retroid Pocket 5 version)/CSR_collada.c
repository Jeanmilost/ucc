/****************************************************************************
 * ==> Simple animated Collada model demo (Cxxdroid + SDL3) ----------------*
 ****************************************************************************
 * Description : A simple animated Collada model demo                       *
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

// uncomment this line to show the skeleton
//#define SHOW_SKELETON

// compactStar engine
#include "SDK/CSR_Common.h"
#include "SDK/CSR_Geometry.h"
#include "SDK/CSR_Collision.h"
#include "SDK/CSR_Vertex.h"
#include "SDK/CSR_Model.h"
#include "SDK/CSR_Collada.h"
#include "SDK/CSR_Renderer.h"
#include "SDK/CSR_Renderer_OpenGL.h"
#include "SDK/CSR_Scene.h"
#include "SDK/CSR_AI.h"
#include "SDK/CSR_DebugHelper.h"

// resource files
#define COLLADA_FILE  "Resources/SimpleAnimDemo.dae"
#define SKYBOX_LEFT   "Resources/skybox_left_small.bmp"
#define SKYBOX_TOP    "Resources/skybox_top_small.bmp"
#define SKYBOX_RIGHT  "Resources/skybox_right_small.bmp"
#define SKYBOX_BOTTOM "Resources/skybox_bottom_small.bmp"
#define SKYBOX_FRONT  "Resources/skybox_front_small.bmp"
#define SKYBOX_BACK   "Resources/skybox_back_small.bmp"

//----------------------------------------------------------------------------
const char* pCubemapFileNames[6] =
{
    SKYBOX_RIGHT,
    SKYBOX_LEFT,
    SKYBOX_TOP,
    SKYBOX_BOTTOM,
    SKYBOX_FRONT,
    SKYBOX_BACK
};
//------------------------------------------------------------------------------
const char g_VSColored[] =
    "precision mediump float;"
    "const float air = 1.0;"
    "const float water = 0.25;"
    "const float eta = air / water;"
    "const float r0 = ((air - water) * (air - water)) / ((air + water) * (air + water));"
    "attribute vec3 csr_aVertices;"
    "attribute vec3 csr_aNormal;"
    "uniform   float csr_uAlpha;"
    "uniform mat4 csr_uProjection;"
    "uniform mat4 csr_uView;"
    "uniform mat4 csr_uModel;"
    "uniform vec4 csr_uCamera;"
    "varying   vec3 csr_vRefraction;"
    "varying   vec3 csr_vReflection;"
    "varying   float csr_fFresnel;"
    "varying   float csr_fAlpha;"
    "void main()"
    "{"
    "    vec4 vertex = csr_uModel * vec4(csr_aVertices, 1.0);"
    "    vec3 incident = normalize(vec3(vertex - csr_uCamera));"
    "    vec3 normal = mat3(csr_uModel) * csr_aNormal;"
    "    csr_vRefraction = refract(incident, normal, eta);"
    "    csr_vReflection = reflect(incident, normal);"
    "    csr_fFresnel = r0 + (1.0 - r0) * pow((1.0 - dot(-incident, normal)), 5.0);"
    "    csr_fAlpha  = csr_uAlpha;"
    "    gl_Position = csr_uProjection * csr_uView * vertex;"
    "}";
//----------------------------------------------------------------------------
const char g_FSColored[] =
    "precision mediump float;"
    "uniform samplerCube csr_sCubemap;"
    "varying vec3        csr_vRefraction;"
    "varying vec3        csr_vReflection;"
    "varying float       csr_fFresnel;"
    "varying float       csr_fAlpha;"
    "void main()"
    "{"
    "    vec4 refractionColor = textureCube(csr_sCubemap, normalize(csr_vRefraction));"
    "    vec4 reflectionColor = textureCube(csr_sCubemap, normalize(csr_vReflection));"
    "    vec4 finalColor      = mix(refractionColor, reflectionColor, csr_fFresnel);"
    "    gl_FragColor         = vec4(finalColor.xyz, finalColor.w * csr_fAlpha);"
    "}";
//------------------------------------------------------------------------------
const char g_VSSkybox[] =
    "precision mediump float;"
    "attribute vec3 csr_aVertices;"
    "uniform   mat4 csr_uProjection;"
    "uniform   mat4 csr_uView;"
    "varying   vec3 csr_vTexCoord;"
    "void main()"
    "{"
    "    csr_vTexCoord = csr_aVertices;"
    "    gl_Position   = csr_uProjection * csr_uView * vec4(csr_aVertices, 1.0);"
    "}";
//------------------------------------------------------------------------------
const char g_FSSkybox[] =
    "precision mediump float;"
    "uniform samplerCube csr_sCubemap;"
    "varying vec3        csr_vTexCoord;"
    "void main()"
    "{"
    "    gl_FragColor = textureCube(csr_sCubemap, csr_vTexCoord);"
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
CSR_Scene*        g_pScene          = 0;
CSR_OpenGLShader* g_pShader         = 0;
CSR_OpenGLShader* g_pSkyboxShader   = 0;
CSR_OpenGLShader* g_pLineShader     = 0;
CSR_Collada*      g_pModel          = 0;
CSR_SceneContext  g_SceneContext;
CSR_Matrix4       g_Matrix;
GLint             g_CameraSlot      = 0;
GLint             g_AlphaSlot       = 0;
float             g_AnimCounter     = 0.0f;
float             g_Angle           = 0.0f;
CSR_OpenGLID      g_ID[2];
//---------------------------------------------------------------------------
void* OnGetShader(const void* pModel, CSR_EModelType type)
{
    if (pModel == g_pScene->m_pSkybox)
        return g_pSkyboxShader;

    csrShaderEnable(g_pShader);

    if (g_AlphaSlot >= 0)
        glUniform1f(g_AlphaSlot, 0.9f);

    return g_pShader;
}
//---------------------------------------------------------------------------
void* OnGetID(const void* pKey)
{
    size_t i;

    for (i = 0; i < 2; ++i)
        if (pKey == g_ID[i].m_pKey)
            return &g_ID[i];

    return 0;
}
//---------------------------------------------------------------------------
void OnDeleteTexture(const CSR_Texture* pTexture)
{
    size_t i;

    for (i = 0; i < 2; ++i)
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
//---------------------------------------------------------------------------
void OnGetColladaIndex(const CSR_Collada* pCollada, size_t* pAnimSetIndex, size_t* pFrameIndex)
{
    *pAnimSetIndex = 0;
    *pFrameIndex   = (((size_t)g_AnimCounter) / 5) % 60;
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

    factor.m_X = 0.2f;
    factor.m_Y = 0.2f;
    factor.m_Z = 0.2f;
    csrMat4Scale(&factor, &scaleMatrix);

    csrMat4Multiply(&scaleMatrix,        &rotateXMatrix, &intermediateMatrix);
    csrMat4Multiply(&intermediateMatrix, &rotateYMatrix, pMatrix);

    pMatrix->m_Table[3][0] =  0.1f;
    pMatrix->m_Table[3][1] = -0.25f;
    pMatrix->m_Table[3][2] = -2.0f;
}
//------------------------------------------------------------------------------
void CreateViewport(float w, float h)
{
    const float zNear  = 0.01f;
    const float zFar   = 100.0f;
    const float fov    = 45.0f;
    const float aspect = w / h;

    csrMat4Perspective(fov, aspect, zNear, zFar, &g_pScene->m_ProjectionMatrix);

    csrShaderEnable(g_pShader);

    GLint projectionSlot = glGetUniformLocation(g_pShader->m_ProgramID, "csr_uProjection");
    glUniformMatrix4fv(projectionSlot, 1, 0, &g_pScene->m_ProjectionMatrix.m_Table[0][0]);

    if (g_pSkyboxShader)
    {
        csrShaderEnable(g_pSkyboxShader);
        projectionSlot = glGetUniformLocation(g_pSkyboxShader->m_ProgramID, "csr_uProjection");
        glUniformMatrix4fv(projectionSlot, 1, 0, &g_pScene->m_ProjectionMatrix.m_Table[0][0]);
    }

    #ifdef SHOW_SKELETON
        if (g_pLineShader)
        {
            csrShaderEnable(g_pLineShader);
            projectionSlot = glGetUniformLocation(g_pLineShader->m_ProgramID, "csr_uProjection");
            glUniformMatrix4fv(projectionSlot, 1, 0, &g_pScene->m_ProjectionMatrix.m_Table[0][0]);
        }
    #endif
}
//------------------------------------------------------------------------------
void on_GLES2_Init(int view_w, int view_h)
{
    CSR_VertexFormat  vertexFormat;
    CSR_VertexCulling vertexCulling;
    CSR_Material      material;
    size_t            i;

    for (i = 0; i < 2; ++i)
        csrOpenGLIDInit(&g_ID[i]);

    g_pScene = csrSceneCreate();

    g_pScene->m_Color.m_R = 0.08f;
    g_pScene->m_Color.m_G = 0.05f;
    g_pScene->m_Color.m_B = 0.25f;
    g_pScene->m_Color.m_A = 1.0f;

    csrMat4Identity(&g_pScene->m_ViewMatrix);

    csrSceneContextInit(&g_SceneContext);
    g_SceneContext.m_fOnGetShader       = OnGetShader;
    g_SceneContext.m_fOnGetID           = OnGetID;
    g_SceneContext.m_fOnGetColladaIndex = OnGetColladaIndex;
    g_SceneContext.m_fOnDeleteTexture   = OnDeleteTexture;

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

    g_pShader = csrOpenGLShaderLoadFromStr(&g_VSColored[0],
                                            sizeof(g_VSColored),
                                           &g_FSColored[0],
                                            sizeof(g_FSColored),
                                            0,
                                            0);

    if (!g_pShader)
    {
        printf("FAILED to compile shader\n");
        return;
    }

    csrShaderEnable(g_pShader);

    g_pShader->m_VertexSlot  = glGetAttribLocation (g_pShader->m_ProgramID, "csr_aVertices");
    g_pShader->m_NormalSlot  = glGetAttribLocation (g_pShader->m_ProgramID, "csr_aNormal");
    g_pShader->m_CubemapSlot = glGetUniformLocation(g_pShader->m_ProgramID, "csr_sCubemap");
    g_CameraSlot             = glGetUniformLocation(g_pShader->m_ProgramID, "csr_uCamera");
    g_AlphaSlot              = glGetUniformLocation(g_pShader->m_ProgramID, "csr_uAlpha");

    if (g_pShader->m_CubemapSlot >= 0)
        glUniform1i(g_pShader->m_CubemapSlot, 0);

    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glDepthFunc(GL_LEQUAL);
    glDepthRangef(0.0f, 1.0f);

    BuildCharMatrix(&g_Matrix);

    if (g_CameraSlot >= 0)
        glUniform4f(g_CameraSlot, g_Matrix.m_Table[3][0], g_Matrix.m_Table[3][1], g_Matrix.m_Table[3][2], 1.0f);

    vertexFormat.m_HasNormal         = 1;
    vertexFormat.m_HasTexCoords      = 0;
    vertexFormat.m_HasPerVertexColor = 0;

    vertexCulling.m_Face = CSR_CF_CCW;
    vertexCulling.m_Type = CSR_CT_None;

    material.m_Color       = 0xFFFFFFFF;
    material.m_Transparent = 1;
    material.m_Wireframe   = 0;

    g_pModel = csrColladaOpen(COLLADA_FILE,
                             &vertexFormat,
                             &vertexCulling,
                             &material,
                              0,
                              0,
                              0,
                              0,
                              0,
                              0);

    csrSceneAddCollada(g_pScene, g_pModel, 1, 0);
    csrSceneAddModelMatrix(g_pScene, g_pModel, &g_Matrix);

    if (g_pModel && g_pModel->m_MeshCount)
    {
        g_ID[0].m_pKey     = &g_pModel->m_pMesh[0].m_Skin.m_CubeMap;
        g_ID[0].m_ID       = csrOpenGLCubemapLoad(pCubemapFileNames);
        g_ID[0].m_UseCount = 1;
    }

    g_pSkyboxShader = csrOpenGLShaderLoadFromStr(&g_VSSkybox[0],
                                                  sizeof(g_VSSkybox),
                                                 &g_FSSkybox[0],
                                                  sizeof(g_FSSkybox),
                                                  0,
                                                  0);

    if (!g_pSkyboxShader)
    {
        printf("Failed to load the skybox shader.\n");
        return;
    }

    csrShaderEnable(g_pSkyboxShader);

    g_pSkyboxShader->m_VertexSlot  = glGetAttribLocation (g_pSkyboxShader->m_ProgramID, "csr_aVertices");
    g_pSkyboxShader->m_CubemapSlot = glGetUniformLocation(g_pSkyboxShader->m_ProgramID, "csr_sCubemap");

    if (g_pSkyboxShader->m_CubemapSlot >= 0)
        glUniform1i(g_pSkyboxShader->m_CubemapSlot, 0);

    g_pScene->m_pSkybox = csrSkyboxCreate(1.0f, 1.0f, 1.0f);

    if (!g_pScene->m_pSkybox)
    {
        printf("Failed to create the skybox.\n");
        return;
    }

    g_ID[1].m_pKey     = &g_pScene->m_pSkybox->m_Skin.m_CubeMap;
    g_ID[1].m_ID       = csrOpenGLCubemapLoad(pCubemapFileNames);
    g_ID[1].m_UseCount = 1;
}
//------------------------------------------------------------------------------
void on_GLES2_Final()
{
    csrSceneRelease(g_pScene, OnDeleteTexture);
    g_pScene = 0;

    csrOpenGLShaderRelease(g_pShader);
    g_pShader = 0;

    csrOpenGLShaderRelease(g_pSkyboxShader);
    g_pSkyboxShader = 0;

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
    g_AnimCounter += timeStep_sec * 100.0f;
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

        csrDebugDrawSkeletonCollada(g_pModel, g_pLineShader, 0, (((size_t)g_AnimCounter) / 5) % 60);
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

    SDL_Window* window = SDL_CreateWindow("Collada Demo", 1920, 1080, SDL_WINDOW_OPENGL | SDL_WINDOW_FULLSCREEN);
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
