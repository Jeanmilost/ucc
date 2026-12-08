/****************************************************************************
 * ==> Nebulus tower (Adapted for Cxxdroid + SDL3 + IQM) -------------------*
 ****************************************************************************
 * Description : Nebulus tower demo                                         *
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
#include "SDK/CSR_Sound.h"
#include "SDK/CSR_DebugHelper.h"

// resource files to load
#define SKYBOX_LEFT          "Resources/nebulus_skybox_left.bmp"
#define SKYBOX_TOP           "Resources/nebulus_skybox_top.bmp"
#define SKYBOX_RIGHT         "Resources/nebulus_skybox_right.bmp"
#define SKYBOX_BOTTOM        "Resources/nebulus_skybox_bottom.bmp"
#define SKYBOX_FRONT         "Resources/nebulus_skybox_front.bmp"
#define SKYBOX_BACK          "Resources/nebulus_skybox_back.bmp"
#define IQM_FILE             "Resources/Robot.iqm"
#define TOWER_TEXTURE_FILE   "Resources/NebulusTowerBlue.bmp"
#define WATER_SOUND_FILE     "Resources/water.wav"
#define FOOTSTEPS_SOUND_FILE "Resources/footsteps_metal.wav"

// 4 textures for the IQM model (indices 0..3) + 1 skybox cubemap (index 4) + 1 tower texture (index 5)
#define TEXTURE_COUNT 6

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
//----------------------------------------------------------------------------
const char g_VSColored[] =
    "precision mediump float;"
    "attribute    vec3 csr_aVertices;"
    "attribute    vec4 csr_aColor;"
    "uniform      mat4 csr_uProjection;"
    "uniform      mat4 csr_uView;"
    "uniform      mat4 csr_uModel;"
    "varying lowp vec4 csr_vColor;"
    "void main(void)"
    "{"
    "    csr_vColor   = csr_aColor;"
    "    gl_Position  = csr_uProjection * csr_uView * csr_uModel * vec4(csr_aVertices, 1.0);"
    "}";
//----------------------------------------------------------------------------
const char g_FSColored[] =
    "precision mediump float;"
    "varying lowp vec4 csr_vColor;"
    "void main(void)"
    "{"
    "    gl_FragColor = csr_vColor;"
    "}";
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
CSR_Scene*                   g_pScene          = 0;
CSR_OpenGLShader*            g_pSkyboxShader   = 0;
CSR_OpenGLShader*            g_pTextureShader  = 0;
CSR_OpenGLShader*            g_pColorShader    = 0;
CSR_SceneContext             g_SceneContext;
CSR_ArcBall                  g_Arcball         = {0};
ALCdevice*                   g_pOpenALDevice   = 0;
ALCcontext*                  g_pOpenALContext  = 0;
CSR_IQM*                     g_pPlayerModel    = 0;
CSR_Mesh*                    g_pTowerMesh      = 0;
CSR_Collider*                g_pPlayerCollider = 0;
CSR_Sound*                   g_pFootstepsSound = 0;
CSR_Matrix4                  g_PlayerMatrix;
CSR_Matrix4                  g_PlayerColliderMatrix;
CSR_Matrix4                  g_TowerMatrix;
size_t                       g_AnimCount       = 0;
size_t                       g_MaxAnimFrame    = 60;
const size_t                 g_PlatformCount   = 22;
float                        g_xPos            = 0.0f;
float                        g_yPos            = 0.0f;
float                        g_zPos            = 0.0f;
float                        g_Distance        = 1.4f;
float                        g_PlayerShift     = 0.25f;
float                        g_WalkOffset      = 1.0f;
float                        g_Angle           = 0.0f;
float                        g_Velocity        = 0.75f;
float                        g_Gravity         = 0.5f;
float                        g_WipeOffset      = 0.0f;
double                       g_ModelWalkTime   = 0.0;
int                          g_Walking         = 0;
CSR_Matrix4                  g_PlatformMatrix      [g_PlatformCount];
CSR_Matrix4                  g_PlatformMatrixTop   [g_PlatformCount];
CSR_Matrix4                  g_PlatformMatrixBottom[g_PlatformCount];
CSR_Collider*                g_PlatformCollider    [g_PlatformCount];
CSR_Mesh*                    g_pPlatformBodyMesh   [g_PlatformCount];
CSR_Mesh*                    g_pPlatformTopMesh    [g_PlatformCount];
CSR_Mesh*                    g_pPlatformBottomMesh [g_PlatformCount];
CSR_OpenGLID                 g_ID[TEXTURE_COUNT];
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
    size_t             i;
    const CSR_Texture* pTexture = (const CSR_Texture*)pKey;

    if (!pTexture)
        return 0;

    // IQM textures are matched by file name (identical to Nebulus Character)
    if (pTexture->m_pFileName)
    {
        size_t id;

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

    // Skybox cubemap (index 4) and Tower texture (index 5) are matched by pointer key
    for (i = 4; i < TEXTURE_COUNT; ++i)
        if (pKey == g_ID[i].m_pKey)
            return &g_ID[i];

    return 0;
}
//---------------------------------------------------------------------------
void* OnGetShader(const void* pModel, CSR_EModelType type)
{
    size_t i;

    if (pModel == g_pPlayerModel || pModel == g_pTowerMesh)
        return g_pTextureShader;
    else
    if (pModel == g_pScene->m_pSkybox)
        return g_pSkyboxShader;

    for (i = 0; i < g_PlatformCount; ++i)
        if (pModel == g_pPlatformBodyMesh[i] || pModel == g_pPlatformTopMesh[i] || pModel == g_pPlatformBottomMesh[i])
            return g_pColorShader;

    return g_pTextureShader;
}
//---------------------------------------------------------------------------
void OnGetIQMIndex(const CSR_IQM* pIQM, size_t* pAnimSetIndex, size_t* pFrameIndex)
{
    *pAnimSetIndex = 0;
    *pFrameIndex   = (g_AnimCount / 10) % g_MaxAnimFrame;
}
//---------------------------------------------------------------------------
void OnDeleteTexture(const CSR_Texture* pTexture)
{
    size_t i;

    if (!pTexture)
        return;

    if (pTexture->m_pFileName)
    {
        size_t id;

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

        return;
    }

    for (i = 4; i < TEXTURE_COUNT; ++i)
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
void BuildModelMatrix(CSR_Matrix4* pMatrix, int isCollider)
{
    CSR_Vector3 axis   = {0};
    CSR_Vector3 factor = {0};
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
    csrMat4Rotate(-g_Angle - ((float)M_PI / 2.0f) * g_WalkOffset, &axis, &rotateYMatrix);

    factor.m_X = isCollider ? 1.0f : 0.1f;
    factor.m_Y = isCollider ? 1.0f : 0.1f;
    factor.m_Z = isCollider ? 1.0f : 0.1f;
    csrMat4Scale(&factor, &scaleMatrix);

    csrMat4Multiply(&scaleMatrix,        &rotateXMatrix, &intermediateMatrix);
    csrMat4Multiply(&intermediateMatrix, &rotateYMatrix, pMatrix);

    pMatrix->m_Table[3][0] = g_xPos - (g_Distance * sinf(g_Angle));
    pMatrix->m_Table[3][1] = g_yPos -  g_PlayerShift;
    pMatrix->m_Table[3][2] = g_zPos + (g_Distance * cosf(g_Angle));
}
//------------------------------------------------------------------------------
void CreateViewport(float w, float h)
{
    const float zNear  = 0.1f;
    const float zFar   = 100.0f;
    const float fov    = 45.0f;
    const float aspect = w / h;
    GLint       uniformSlot;

    csrMat4Perspective(fov, aspect, zNear, zFar, &g_pScene->m_ProjectionMatrix);

    if (g_pSkyboxShader)
    {
        csrShaderEnable(g_pSkyboxShader);
        uniformSlot = glGetUniformLocation(g_pSkyboxShader->m_ProgramID, "csr_uProjection");
        glUniformMatrix4fv(uniformSlot, 1, 0, &g_pScene->m_ProjectionMatrix.m_Table[0][0]);
    }

    if (g_pTextureShader)
    {
        csrShaderEnable(g_pTextureShader);
        uniformSlot = glGetUniformLocation(g_pTextureShader->m_ProgramID, "csr_uProjection");
        glUniformMatrix4fv(uniformSlot, 1, 0, &g_pScene->m_ProjectionMatrix.m_Table[0][0]);
    }

    if (g_pColorShader)
    {
        csrShaderEnable(g_pColorShader);
        uniformSlot = glGetUniformLocation(g_pColorShader->m_ProgramID, "csr_uProjection");
        glUniformMatrix4fv(uniformSlot, 1, 0, &g_pScene->m_ProjectionMatrix.m_Table[0][0]);
    }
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
//------------------------------------------------------------------------------
void on_GLES2_Init(int view_w, int view_h)
{
    CSR_VertexFormat  vertexFormat;
    CSR_VertexCulling vertexCulling;
    CSR_Material      material;
    CSR_PixelBuffer*  pPixelBuffer = 0;
    float             step;
    float             heightStep;
    size_t            i;
    GLint             uniformSlot;

    for (i = 0; i < TEXTURE_COUNT; ++i)
        csrOpenGLIDInit(&g_ID[i]);

    // initialize OpenAL
    csrSoundInitializeOpenAL(&g_pOpenALDevice, &g_pOpenALContext);

    // initialize the scene
    g_pScene = csrSceneCreate();

    // configure the scene color background
    g_pScene->m_Color.m_R = 0.08f;
    g_pScene->m_Color.m_G = 0.12f;
    g_pScene->m_Color.m_B = 0.17f;
    g_pScene->m_Color.m_A = 1.0f;

    // configure the scene view and projection matrices
    csrMat4Identity(&g_pScene->m_ViewMatrix);
    CreateViewport((float)view_w, (float)view_h);

    // configure OpenGL depth testing
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glDepthFunc(GL_LEQUAL);
    glDepthRangef(0.0f, 1.0f);

    // configure the scene context
    csrSceneContextInit(&g_SceneContext);
    g_SceneContext.m_fOnGetShader     = OnGetShader;
    g_SceneContext.m_fOnGetID         = OnGetID;
    g_SceneContext.m_fOnGetIQMIndex   = OnGetIQMIndex;
    g_SceneContext.m_fOnDeleteTexture = OnDeleteTexture;
    g_SceneContext.m_fOnSceneBegin    = OnSceneBegin;
    g_SceneContext.m_fOnSceneEnd      = OnSceneEnd;

    // initialize the arcball
    g_Arcball.m_Position.m_X = g_xPos;
    g_Arcball.m_Position.m_Y = g_yPos;
    g_Arcball.m_Position.m_Z = g_zPos;
    g_Arcball.m_AngleX       = 0.0f;
    g_Arcball.m_AngleY       = g_Angle;
    g_Arcball.m_Radius       = 4.0f;

    // load the skybox shader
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

    uniformSlot = glGetUniformLocation(g_pSkyboxShader->m_ProgramID, "csr_uProjection");
    glUniformMatrix4fv(uniformSlot, 1, 0, &g_pScene->m_ProjectionMatrix.m_Table[0][0]);

    uniformSlot = glGetUniformLocation(g_pSkyboxShader->m_ProgramID, "csr_uView");
    glUniformMatrix4fv(uniformSlot, 1, 0, &g_pScene->m_ViewMatrix.m_Table[0][0]);

    g_pSkyboxShader->m_VertexSlot  = glGetAttribLocation (g_pSkyboxShader->m_ProgramID, "csr_aVertices");
    g_pSkyboxShader->m_CubemapSlot = glGetUniformLocation(g_pSkyboxShader->m_ProgramID, "csr_sCubemap");

    if (g_pSkyboxShader->m_CubemapSlot >= 0)
        glUniform1i(g_pSkyboxShader->m_CubemapSlot, 0);

    // create the skybox
    g_pScene->m_pSkybox = csrSkyboxCreate(1.0f, 1.0f, 1.0f);

    if (g_pScene->m_pSkybox)
    {
        g_ID[4].m_pKey     = &g_pScene->m_pSkybox->m_Skin.m_CubeMap;
        g_ID[4].m_ID       = csrOpenGLCubemapLoad(pCubemapFileNames);
        g_ID[4].m_UseCount = 1;
    }

    // load the texture shader
    g_pTextureShader = csrOpenGLShaderLoadFromStr(&g_VSTextured[0],
                                                  sizeof(g_VSTextured),
                                                 &g_FSTextured[0],
                                                  sizeof(g_FSTextured),
                                                  0,
                                                  0);

    if (!g_pTextureShader)
    {
        printf("Failed to load the texture shader.\n");
        return;
    }

    csrShaderEnable(g_pTextureShader);

    uniformSlot = glGetUniformLocation(g_pTextureShader->m_ProgramID, "csr_uProjection");
    glUniformMatrix4fv(uniformSlot, 1, 0, &g_pScene->m_ProjectionMatrix.m_Table[0][0]);

    uniformSlot = glGetUniformLocation(g_pTextureShader->m_ProgramID, "csr_uView");
    glUniformMatrix4fv(uniformSlot, 1, 0, &g_pScene->m_ViewMatrix.m_Table[0][0]);

    g_pTextureShader->m_VertexSlot   = glGetAttribLocation (g_pTextureShader->m_ProgramID, "csr_aVertices");
    g_pTextureShader->m_ColorSlot    = glGetAttribLocation (g_pTextureShader->m_ProgramID, "csr_aColor");
    g_pTextureShader->m_TexCoordSlot = glGetAttribLocation (g_pTextureShader->m_ProgramID, "csr_aTexCoord");
    g_pTextureShader->m_TextureSlot  = glGetUniformLocation(g_pTextureShader->m_ProgramID, "csr_sColorMap");

    if (g_pTextureShader->m_TextureSlot >= 0)
        glUniform1i(g_pTextureShader->m_TextureSlot, 0);

    // configure the vertex format
    vertexFormat.m_HasNormal         = 0;
    vertexFormat.m_HasTexCoords      = 1;
    vertexFormat.m_HasPerVertexColor = 1;

    vertexCulling.m_Face = CSR_CF_CCW;
    vertexCulling.m_Type = CSR_CT_None;

    material.m_Color       = 0xFFFFFFFF;
    material.m_Transparent = 0;
    material.m_Wireframe   = 0;
    material.m_uScale      = 1.0f;
    material.m_vScale      = 1.0f;

    // load the IQM model
    g_pPlayerModel = csrIQMOpen(IQM_FILE,
                               &vertexFormat,
                               &vertexCulling,
                               &material,
                                0,
                                0,
                                0,
                                OnLoadTexture,
                                OnApplySkin,
                                OnDeleteTexture);

    BuildModelMatrix(&g_PlayerMatrix, 0);

    // The rendered model needs a -90 degree X correction, but the capsule
    // collider is defined along its local Y axis and must remain upright.
    // Keep its rotation/scale matrix independent from the visual model.
    csrMat4Identity(&g_PlayerColliderMatrix);

    // create the player collider
    g_pPlayerCollider               = csrColliderCreate();
    g_pPlayerCollider->m_State      = CSR_CS_Dynamic;
    // Match the collider center to the player's actual world position.
    g_pPlayerCollider->m_Pos.m_X    = g_PlayerMatrix.m_Table[3][0];
    g_pPlayerCollider->m_Pos.m_Y    = g_PlayerMatrix.m_Table[3][1];
    g_pPlayerCollider->m_Pos.m_Z    = g_PlayerMatrix.m_Table[3][2];
    g_pPlayerCollider->m_Radius     = 0.15f;
    g_pPlayerCollider->m_TopY       = 0.15f;
    g_pPlayerCollider->m_BottomY    = 0.0f;
    g_pPlayerCollider->m_fOnSupport = csrGJKSupportCapsule;
    csrColliderSetRS(&g_PlayerColliderMatrix, g_pPlayerCollider);

    // add the IQM model to the scene
    if (g_pPlayerModel)
    {
        CSR_SceneItem* pSceneItem = csrSceneAddIQM(g_pScene, g_pPlayerModel, 0, 0);

        if (pSceneItem)
        {
            pSceneItem->m_CollisionType = CSR_CO_GJK;
            pSceneItem->m_pCollider     = g_pPlayerCollider;
        }

        csrSceneAddModelMatrix(g_pScene, g_pPlayerModel, &g_PlayerMatrix);
    }

    // load the player footsteps sound file (safely)
    if (g_pOpenALDevice && g_pOpenALContext)
    {
        g_pFootstepsSound = csrSoundOpenWavFile(g_pOpenALDevice, g_pOpenALContext, FOOTSTEPS_SOUND_FILE);

        if (g_pFootstepsSound)
        {
            csrSoundLoop(g_pFootstepsSound, 1);
            csrSoundChangeVolume(g_pFootstepsSound, 1.0f);
            csrSoundStop(g_pFootstepsSound);
        }
    }

    // set vertex format for textured models
    vertexFormat.m_Type              = CSR_VT_Triangles;
    vertexFormat.m_HasNormal         = 0;
    vertexFormat.m_HasTexCoords      = 1;
    vertexFormat.m_HasPerVertexColor = 1;

    vertexCulling.m_Face = CSR_CF_CCW;
    vertexCulling.m_Type = CSR_CT_Back;

    material.m_Color  = 0xFFFFFFFF;
    material.m_uScale = 10.0f;
    material.m_vScale = 10.0f;

    // create the tower
    g_pTowerMesh = csrShapeCreateCylinder(1.2f, 1.2f, 10.0f, 50, &vertexFormat, &vertexCulling, &material, 0);

    // load tower texture
    pPixelBuffer = csrPixelBufferFromBitmapFile(TOWER_TEXTURE_FILE);

    if (pPixelBuffer && g_pTowerMesh)
    {
        g_ID[5].m_pKey     = &g_pTowerMesh->m_Skin.m_Texture;
        g_ID[5].m_ID       = csrOpenGLTextureFromPixelBuffer(pPixelBuffer);
        g_ID[5].m_UseCount = 1;

        if ((GLuint)g_ID[5].m_ID != M_CSR_Error_Code)
        {
            glBindTexture(GL_TEXTURE_2D, (GLuint)g_ID[5].m_ID);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        }

        csrPixelBufferRelease(pPixelBuffer);
    }

    csrMat4Identity(&g_TowerMatrix);
    g_TowerMatrix.m_Table[3][1] = 0.0f;

    if (g_pTowerMesh)
    {
        csrSceneAddMesh(g_pScene, g_pTowerMesh, 0, 0);
        csrSceneAddModelMatrix(g_pScene, g_pTowerMesh, &g_TowerMatrix);
    }

    // load the color shader
    g_pColorShader = csrOpenGLShaderLoadFromStr(&g_VSColored[0],
                                                 sizeof(g_VSColored),
                                                &g_FSColored[0],
                                                 sizeof(g_FSColored),
                                                 0,
                                                 0);

    if (!g_pColorShader)
    {
        printf("Failed to load the color shader.\n");
        return;
    }

    csrShaderEnable(g_pColorShader);

    uniformSlot = glGetUniformLocation(g_pColorShader->m_ProgramID, "csr_uProjection");
    glUniformMatrix4fv(uniformSlot, 1, 0, &g_pScene->m_ProjectionMatrix.m_Table[0][0]);

    uniformSlot = glGetUniformLocation(g_pColorShader->m_ProgramID, "csr_uView");
    glUniformMatrix4fv(uniformSlot, 1, 0, &g_pScene->m_ViewMatrix.m_Table[0][0]);

    g_pColorShader->m_VertexSlot = glGetAttribLocation(g_pColorShader->m_ProgramID, "csr_aVertices");
    g_pColorShader->m_ColorSlot  = glGetAttribLocation(g_pColorShader->m_ProgramID, "csr_aColor");

    // set vertex format for colored models
    vertexFormat.m_Type              = CSR_VT_Triangles;
    vertexFormat.m_HasNormal         = 0;
    vertexFormat.m_HasTexCoords      = 0;
    vertexFormat.m_HasPerVertexColor = 1;

    step       = ((float)M_PI * 2.0f) / (float)g_PlatformCount;
    heightStep = 0.05f;

    // create first platform row
    for (i = 0; i < g_PlatformCount; ++i)
    {
        CSR_Vector3 axis;

        csrMat4Identity(&g_PlatformMatrix[i]);
        g_PlatformMatrix[i].m_Table[3][0] =  g_Distance * sinf(i * step);
        g_PlatformMatrix[i].m_Table[3][1] = -0.44f + (i >= (g_PlatformCount >> 1) ? (g_PlatformCount - i) * heightStep : i * heightStep);
        g_PlatformMatrix[i].m_Table[3][2] =  g_Distance * cosf(i * step);

        material.m_Color = 0x69615eff;
        g_pPlatformBodyMesh[i] = csrShapeCreateCylinder(0.2f, 0.2f, 0.1f, 15, &vertexFormat, &vertexCulling, &material, 0);

        g_PlatformCollider[i]               =  csrColliderCreate();
        g_PlatformCollider[i]->m_State      =  CSR_CS_Static;
        g_PlatformCollider[i]->m_Pos.m_X    =  g_PlatformMatrix[i].m_Table[3][0];
        g_PlatformCollider[i]->m_Pos.m_Y    =  g_PlatformMatrix[i].m_Table[3][1];
        g_PlatformCollider[i]->m_Pos.m_Z    =  g_PlatformMatrix[i].m_Table[3][2];
        g_PlatformCollider[i]->m_Radius     =  0.2f;
        g_PlatformCollider[i]->m_TopY       =  0.05f;
        g_PlatformCollider[i]->m_BottomY    = -0.05f;
        g_PlatformCollider[i]->m_fOnSupport =  csrGJKSupportCylinder;
        csrColliderSetRS(&g_PlatformMatrix[i], g_PlatformCollider[i]);

        CSR_SceneItem* pSceneItem   = csrSceneAddMesh(g_pScene, g_pPlatformBodyMesh[i], 0, 0);
        pSceneItem->m_CollisionType = CSR_CO_GJK;
        pSceneItem->m_pCollider     = g_PlatformCollider[i];
        csrSceneAddModelMatrix(g_pScene, g_pPlatformBodyMesh[i], &g_PlatformMatrix[i]);

        axis.m_X = 1.0f;
        axis.m_Y = 0.0f;
        axis.m_Z = 0.0f;
        csrMat4Rotate(-((float)M_PI / 2.0f), &axis, &g_PlatformMatrixTop[i]);

        g_PlatformMatrixTop[i].m_Table[3][0] = g_PlatformMatrix[i].m_Table[3][0];
        g_PlatformMatrixTop[i].m_Table[3][1] = g_PlatformMatrix[i].m_Table[3][1] + 0.05f;
        g_PlatformMatrixTop[i].m_Table[3][2] = g_PlatformMatrix[i].m_Table[3][2];

        material.m_Color = 0xcfc7c4ff;
        g_pPlatformTopMesh[i] = csrShapeCreateDisk(0.0f, 0.0f, 0.2f, 15, &vertexFormat, &vertexCulling, &material, 0);

        csrSceneAddMesh(g_pScene, g_pPlatformTopMesh[i], 0, 0);
        csrSceneAddModelMatrix(g_pScene, g_pPlatformTopMesh[i], &g_PlatformMatrixTop[i]);

        csrMat4Rotate(((float)M_PI / 2.0f), &axis, &g_PlatformMatrixBottom[i]);

        g_PlatformMatrixBottom[i].m_Table[3][0] = g_PlatformMatrix[i].m_Table[3][0];
        g_PlatformMatrixBottom[i].m_Table[3][1] = g_PlatformMatrix[i].m_Table[3][1] - 0.05f;
        g_PlatformMatrixBottom[i].m_Table[3][2] = g_PlatformMatrix[i].m_Table[3][2];

        g_pPlatformBottomMesh[i] = csrShapeCreateDisk(0.0f, 0.0f, 0.2f, 15, &vertexFormat, &vertexCulling, &material, 0);

        csrSceneAddMesh(g_pScene, g_pPlatformBottomMesh[i], 0, 0);
        csrSceneAddModelMatrix(g_pScene, g_pPlatformBottomMesh[i], &g_PlatformMatrixBottom[i]);
    }
}
//------------------------------------------------------------------------------
void on_GLES2_Final()
{
    csrSceneRelease(g_pScene, OnDeleteTexture);
    g_pScene = 0;

    csrOpenGLShaderRelease(g_pColorShader);
    g_pColorShader = 0;

    csrOpenGLShaderRelease(g_pTextureShader);
    g_pTextureShader = 0;

    csrOpenGLShaderRelease(g_pSkyboxShader);
    g_pSkyboxShader = 0;

    if (g_pFootstepsSound)
    {
        csrSoundStop(g_pFootstepsSound);
        csrSoundRelease(g_pFootstepsSound);
    }

    if (g_pOpenALDevice || g_pOpenALContext)
        csrSoundReleaseOpenAL(g_pOpenALDevice, g_pOpenALContext);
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
    CSR_CollisionInput   colInput;
    CSR_CollisionOutput* pColOutput;

    if (g_WipeOffset > 0.0f)
    {
        g_Walking    = 1;
        g_WalkOffset = 1.0f;
    }
    else
    if (g_WipeOffset < 0.0f)
    {
        g_Walking    =  1;
        g_WalkOffset = -1.0f;
    }
    else
        g_Walking = 0;

    g_yPos -= g_Gravity * timeStep_sec;

    if (g_Walking)
    {
        g_Angle += g_Velocity * (float)g_WalkOffset * timeStep_sec;

        g_ModelWalkTime += (double)timeStep_sec;

        while (g_ModelWalkTime >= 0.001)
        {
            ++g_AnimCount;
            g_ModelWalkTime -= 0.001;
        }

        if (g_pFootstepsSound && !csrSoundIsPlaying(g_pFootstepsSound))
            csrSoundPlay(g_pFootstepsSound);
    }
    else
    {
        g_AnimCount = 0;

        if (g_pFootstepsSound && csrSoundIsPlaying(g_pFootstepsSound))
            csrSoundStop(g_pFootstepsSound);
    }

    BuildModelMatrix(&g_PlayerMatrix, 0);

    if (g_pPlayerCollider)
    {
        g_pPlayerCollider->m_Pos.m_X = g_xPos - (g_Distance * sinf(g_Angle));
        g_pPlayerCollider->m_Pos.m_Y = g_yPos -  g_PlayerShift;
        g_pPlayerCollider->m_Pos.m_Z = g_zPos + (g_Distance * cosf(g_Angle));
    }

    csrCollisionInputInit(&colInput);
    pColOutput = csrCollisionOutputCreate();

    csrSceneDetectCollision(g_pScene, &colInput, pColOutput, 0);

    if (pColOutput && pColOutput->m_pColliders && pColOutput->m_pColliders->m_Count)
    {
        g_yPos += pColOutput->m_MinTransVec.m_Y;

        g_PlayerMatrix.m_Table[3][0] = g_xPos - (g_Distance * sinf(g_Angle));
        g_PlayerMatrix.m_Table[3][1] = g_yPos -  g_PlayerShift;
        g_PlayerMatrix.m_Table[3][2] = g_zPos + (g_Distance * cosf(g_Angle));

        if (g_pPlayerCollider)
        {
            g_pPlayerCollider->m_Pos.m_X = g_xPos - (g_Distance * sinf(g_Angle));
            g_pPlayerCollider->m_Pos.m_Y = g_yPos -  g_PlayerShift;
            g_pPlayerCollider->m_Pos.m_Z = g_zPos + (g_Distance * cosf(g_Angle));
        }
    }

    csrCollisionOutputRelease(pColOutput);

    g_Arcball.m_Position.m_X =  g_xPos;
    g_Arcball.m_Position.m_Y = -g_yPos;
    g_Arcball.m_Position.m_Z =  g_zPos;
    g_Arcball.m_AngleY       =  g_Angle;

    csrSceneArcBallToMatrix(&g_Arcball, &g_pScene->m_ViewMatrix);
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
{
    g_WipeOffset = 0.0f;
}
//------------------------------------------------------------------------------
void on_GLES2_TouchMove(float prev_x, float prev_y, float x, float y)
{
    g_WipeOffset = (x - prev_x);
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

    // Request OpenGL ES 2.0 context
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,  SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,            24);

    // create fullscreen window on Retroid Pocket 5 (1920x1080)
    SDL_Window* window = SDL_CreateWindow("Nebulus Tower", 1920, 1080, SDL_WINDOW_OPENGL | SDL_WINDOW_FULLSCREEN);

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

        Uint64 now = SDL_GetTicks();
        float  dt  = (float)(now - lastTime) / 1000.0f;
        lastTime   = now;

        // Avoid huge delta time spikes on first frame or pause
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
