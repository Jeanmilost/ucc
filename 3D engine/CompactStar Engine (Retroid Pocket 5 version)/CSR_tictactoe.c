/****************************************************************************
 * ==> Tic-tac-toe game (Cxxdroid + SDL3) ----------------------------------*
 ****************************************************************************
 * Description : A complete tic-tac-toe game using a mimimax algorithm      *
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
#include "SDK/CSR_Scene.h"
#include "SDK/CSR_Renderer.h"
#include "SDK/CSR_Renderer_OpenGL.h"

// texture files
#define PLAYFIELD_TEXTURE "Resources/playfield.bmp"
#define CROSS_TEXTURE     "Resources/cross.bmp"
#define ROUND_TEXTURE     "Resources/round.bmp"
#define YOUWON_TEXTURE    "Resources/youwon.bmp"
#define YOULOOSE_TEXTURE  "Resources/youloose.bmp"
#define EQUALITY_TEXTURE  "Resources/equality.bmp"

// player pawn
#define M_Player_Pawn   CSR_PA_Cross
#define M_Computer_Pawn CSR_PA_Round

// configure which player will begin the game
#define M_Starting_Player CSR_PL_Computer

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
typedef enum
{
    CSR_PL_Computer      = -1,
    CSR_PL_None          =  0,
    CSR_PL_Player        =  1,
    CSR_PL_SkipRendering =  2
} CSR_EPlayer;
//------------------------------------------------------------------------------
typedef enum
{
    CSR_PA_None,
    CSR_PA_Round,
    CSR_PA_Cross
} CSR_EPawn;
//------------------------------------------------------------------------------
/**
* Playfield cell
*/
typedef struct
{
    unsigned    m_X;
    unsigned    m_Y;
    CSR_EPawn   m_Pawn;
    CSR_Vector2 m_Pos;
    CSR_Rect    m_TouchArea;
    CSR_Matrix4 m_Matrix_Cross;
    CSR_Matrix4 m_Matrix_Round;
} CSR_Cell;
//------------------------------------------------------------------------------
CSR_OpenGLShader* g_pShader         = 0;
CSR_Scene*        g_pScene          = 0;
CSR_Mesh*         g_pPlayfield      = 0;
CSR_Mesh*         g_pCross          = 0;
CSR_Mesh*         g_pRound          = 0;
CSR_Mesh*         g_pYouWonMsg      = 0;
CSR_Mesh*         g_pYouLooseMsg    = 0;
CSR_Mesh*         g_pEqualityMsg    = 0;
CSR_EPlayer       g_IsPlaying       = M_Starting_Player;
int               g_UseOpening      = 1;
int               g_GameOver        = 0;
float             g_ScreenWidth     = 0.0f;
float             g_ScreenHeight    = 0.0f;
CSR_Matrix4*      g_pPawnMatrix     = 0;
CSR_Matrix4       g_PlayfieldMatrix;
CSR_Matrix4       g_YouWonMatrix;
CSR_Matrix4       g_YouLooseMatrix;
CSR_Matrix4       g_EqualityMatrix;
CSR_Cell          g_Cells[3][3];
CSR_SceneContext  g_SceneContext;
CSR_OpenGLID      g_ID[6];
//------------------------------------------------------------------------------
int IsOnLeftDiagonal(const CSR_Cell* pCell)
{
    if (pCell->m_X == pCell->m_Y)
        return 1;

    return 0;
}
//------------------------------------------------------------------------------
int IsOnRightDiagonal(const CSR_Cell* pCell)
{
    if (pCell->m_X + pCell->m_Y == 2)
        return 1;

    return 0;
}
//------------------------------------------------------------------------------
int IsOnCompleteLine(const CSR_Cell* pCell, CSR_EPawn pawn)
{
    unsigned i;
    unsigned j;
    unsigned horiz     = 0;
    unsigned vert      = 0;
    unsigned lDiagonal = 0;
    unsigned rDiagonal = 0;

    for (j = 0; j < 3; ++j)
        for (i = 0; i < 3; ++i)
        {
            CSR_Cell* pCellToCheck = &g_Cells[i][j];

            if (pCellToCheck->m_X == pCell->m_X && pCellToCheck->m_Pawn == pawn)
                ++horiz;

            if (pCellToCheck->m_Y == pCell->m_Y && pCellToCheck->m_Pawn == pawn)
                ++vert;

            if (IsOnLeftDiagonal(pCell) && IsOnLeftDiagonal(pCellToCheck) && pCellToCheck->m_Pawn == pawn)
                ++lDiagonal;

            if (IsOnRightDiagonal(pCell) && IsOnRightDiagonal(pCellToCheck) && pCellToCheck->m_Pawn == pawn)
                ++rDiagonal;
        }

    if (horiz == 3 || vert == 3 || rDiagonal == 3 || lDiagonal == 3)
        return 1;

    return 0;
}
//------------------------------------------------------------------------------
int IsGameOver()
{
    unsigned i;
    unsigned j;
    unsigned occupiedCell = 0;

    for (j = 0; j < 3; ++j)
        for (i = 0; i < 3; ++i)
        {
            CSR_Cell* pCell = &g_Cells[i][j];

            if (pCell->m_Pawn != CSR_PA_None)
                ++occupiedCell;
        }

    return (occupiedCell >= 9);
}
//------------------------------------------------------------------------------
CSR_EPlayer HasWin()
{
    unsigned i;
    unsigned j;

    for (j = 0; j < 3; ++j)
        for (i = 0; i < 3; ++i)
        {
            CSR_Cell* pCell = &g_Cells[i][j];

            if (IsOnCompleteLine(pCell, M_Player_Pawn))
                return CSR_PL_Player;

            if (IsOnCompleteLine(pCell, M_Computer_Pawn))
                return CSR_PL_Computer;
        }

    return CSR_PL_None;
}
//---------------------------------------------------------------------------
int MiniMax(CSR_EPlayer player, CSR_Cell** pBestCell, int deep)
{
    unsigned i;
    unsigned j;

    int sum = (1 << 20);
    int max = -sum;
    int min =  sum;

    CSR_EPlayer winner = HasWin();

    if (winner == CSR_PL_Player)
        return CSR_PL_Player;
    else
    if (winner == CSR_PL_Computer)
        return CSR_PL_Computer;
    else
    if (IsGameOver())
        return 0;

    for (j = 0; j < 3; ++j)
        for (i = 0; i < 3; ++i)
        {
            CSR_Cell* pCell = &g_Cells[i][j];

            if (pCell->m_Pawn != CSR_PA_None)
                continue;

            switch (player)
            {
                case CSR_PL_Player:
                {
                    pCell->m_Pawn = M_Player_Pawn;
                    int result = MiniMax(CSR_PL_Computer, pBestCell, deep + 1);
                    pCell->m_Pawn = CSR_PA_None;

                    if (result > max)
                    {
                        max = result;

                        if (!deep)
                            *pBestCell = pCell;
                    }

                    continue;
                }

                case CSR_PL_Computer:
                {
                    pCell->m_Pawn = M_Computer_Pawn;
                    int result = MiniMax(CSR_PL_Player, pBestCell, deep + 1);
                    pCell->m_Pawn = CSR_PA_None;

                    if (result < min)
                    {
                        min = result;

                        if (!deep)
                            *pBestCell = pCell;
                    }

                    continue;
                }

                default:
                    continue;
            }
        }

    if (player == CSR_PL_Player)
        return max;

    return min;
}
//---------------------------------------------------------------------------
void ClearPlayfield()
{
    unsigned i;
    unsigned j;

    g_IsPlaying = M_Starting_Player;
    g_GameOver  = 0;

    g_YouWonMatrix.m_Table[3][0]   = 9999.0f;
    g_YouWonMatrix.m_Table[3][1]   = 9999.0f;
    g_YouLooseMatrix.m_Table[3][0] = 9999.0f;
    g_YouLooseMatrix.m_Table[3][1] = 9999.0f;
    g_EqualityMatrix.m_Table[3][0] = 9999.0f;
    g_EqualityMatrix.m_Table[3][1] = 9999.0f;

    for (j = 0; j < 3; ++j)
        for (i = 0; i < 3; ++i)
        {
            g_Cells[i][j].m_Pawn = CSR_PA_None;

            g_Cells[i][j].m_Matrix_Cross.m_Table[3][0] = 9999.0f;
            g_Cells[i][j].m_Matrix_Cross.m_Table[3][1] = 9999.0f;

            g_Cells[i][j].m_Matrix_Round.m_Table[3][0] = 9999.0f;
            g_Cells[i][j].m_Matrix_Round.m_Table[3][1] = 9999.0f;
        }
}
//---------------------------------------------------------------------------
int SetPawn(CSR_EPawn pawn, unsigned x, unsigned y)
{
    if (x > 2 || y > 2)
        return 0;

    if (g_Cells[x][y].m_Pawn != CSR_PA_None)
        return 0;

    g_Cells[x][y].m_Pawn = pawn;

    switch (pawn)
    {
        case CSR_PA_Cross:
            g_Cells[x][y].m_Matrix_Cross.m_Table[3][0] = g_Cells[x][y].m_Pos.m_X;
            g_Cells[x][y].m_Matrix_Cross.m_Table[3][1] = g_Cells[x][y].m_Pos.m_Y;
            break;

        case CSR_PA_Round:
            g_Cells[x][y].m_Matrix_Round.m_Table[3][0] = g_Cells[x][y].m_Pos.m_X;
            g_Cells[x][y].m_Matrix_Round.m_Table[3][1] = g_Cells[x][y].m_Pos.m_Y;
            break;

        default:
            break;
    }

    return 1;
}
//---------------------------------------------------------------------------
void ApplySkin(size_t index, const CSR_Skin* pSkin)
{
    g_ID[index].m_pKey     = (void*)(&pSkin->m_Texture);
    g_ID[index].m_ID       = csrOpenGLTextureFromPixelBuffer(pSkin->m_Texture.m_pBuffer);
    g_ID[index].m_UseCount = 1;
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
void* OnGetShader(const void* pModel, CSR_EModelType type)
{
    return g_pShader;
}
//---------------------------------------------------------------------------
void* OnGetID(const void* pKey)
{
    size_t i;

    for (i = 0; i < 6; ++i)
        if (pKey == g_ID[i].m_pKey)
            return &g_ID[i];

    return 0;
}
//---------------------------------------------------------------------------
void OnDeleteTexture(const CSR_Texture* pTexture)
{
    size_t i;

    for (i = 0; i < 6; ++i)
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
    const float zNear  = 0.01f;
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
    CSR_Material      material;
    size_t            i;
    size_t            j;
    float             step;

    srand((unsigned int)time(0));

    for (i = 0; i < 6; ++i)
        csrOpenGLIDInit(&g_ID[i]);

    g_pScene = csrSceneCreate();

    csrSceneContextInit(&g_SceneContext);
    g_SceneContext.m_fOnSceneBegin = OnSceneBegin;
    g_SceneContext.m_fOnSceneEnd   = OnSceneEnd;
    g_SceneContext.m_fOnGetShader  = OnGetShader;
    g_SceneContext.m_fOnGetID      = OnGetID;

    g_pScene->m_Color.m_R = 1.0f;
    g_pScene->m_Color.m_G = 1.0f;
    g_pScene->m_Color.m_B = 1.0f;
    g_pScene->m_Color.m_A = 1.0f;

    csrMat4Identity(&g_pScene->m_ProjectionMatrix);
    csrMat4Identity(&g_pScene->m_ViewMatrix);
    csrMat4Identity(&g_PlayfieldMatrix);
    csrMat4Identity(&g_YouWonMatrix);
    csrMat4Identity(&g_YouLooseMatrix);
    csrMat4Identity(&g_EqualityMatrix);

    g_ScreenWidth  = (float)view_w;
    g_ScreenHeight = (float)view_h;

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

    material.m_Color       = 0xffffffff;
    material.m_Transparent = 0;
    material.m_Wireframe   = 0;
    material.m_uScale      = 1.0f;
    material.m_vScale      = 1.0f;

    g_pPlayfield   = csrShapeCreateSurface(0.8f, 0.8f, &vf, &vc, &material, 0);
    g_pCross       = csrShapeCreateSurface(0.2f, 0.2f, &vf, &vc, &material, 0);
    g_pRound       = csrShapeCreateSurface(0.2f, 0.2f, &vf, &vc, &material, 0);
    g_pYouWonMsg   = csrShapeCreateSurface(0.2f, 0.1f, &vf, &vc, &material, 0);
    g_pYouLooseMsg = csrShapeCreateSurface(0.2f, 0.1f, &vf, &vc, &material, 0);
    g_pEqualityMsg = csrShapeCreateSurface(0.2f, 0.1f, &vf, &vc, &material, 0);

    csrSceneAddMesh(g_pScene, g_pPlayfield, 0, 0);
    csrSceneAddModelMatrix(g_pScene, g_pPlayfield, &g_PlayfieldMatrix);

    csrSceneAddMesh(g_pScene, g_pCross, 0, 0);
    csrSceneAddMesh(g_pScene, g_pRound, 0, 0);

    csrSceneAddMesh(g_pScene, g_pYouWonMsg,   0, 0);
    csrSceneAddMesh(g_pScene, g_pYouLooseMsg, 0, 0);
    csrSceneAddMesh(g_pScene, g_pEqualityMsg, 0, 0);
    csrSceneAddModelMatrix(g_pScene, g_pYouWonMsg,   &g_YouWonMatrix);
    csrSceneAddModelMatrix(g_pScene, g_pYouLooseMsg, &g_YouLooseMatrix);
    csrSceneAddModelMatrix(g_pScene, g_pEqualityMsg, &g_EqualityMatrix);

    step = 0.28f;

    for (j = 0; j < 3; ++j)
        for (i = 0; i < 3; ++i)
        {
            g_Cells[i][j].m_X = (unsigned)i;
            g_Cells[i][j].m_Y = (unsigned)j;

            g_Cells[i][j].m_Pos.m_X = step - (i * step);
            g_Cells[i][j].m_Pos.m_Y = step - (j * step);

            csrMat4Identity(&g_Cells[i][j].m_Matrix_Cross);
            csrMat4Identity(&g_Cells[i][j].m_Matrix_Round);

            csrSceneAddModelMatrix(g_pScene, g_pCross, &g_Cells[i][j].m_Matrix_Cross);
            csrSceneAddModelMatrix(g_pScene, g_pRound, &g_Cells[i][j].m_Matrix_Round);
        }

    g_pPlayfield->m_Skin.m_Texture.m_pBuffer = csrPixelBufferFromBitmapFile(PLAYFIELD_TEXTURE);
    ApplySkin(0, &g_pPlayfield->m_Skin);
    csrPixelBufferRelease(g_pPlayfield->m_Skin.m_Texture.m_pBuffer);
    g_pPlayfield->m_Skin.m_Texture.m_pBuffer = 0;

    g_pCross->m_Skin.m_Texture.m_pBuffer = csrPixelBufferFromBitmapFile(CROSS_TEXTURE);
    ApplySkin(1, &g_pCross->m_Skin);
    csrPixelBufferRelease(g_pCross->m_Skin.m_Texture.m_pBuffer);
    g_pCross->m_Skin.m_Texture.m_pBuffer = 0;

    g_pRound->m_Skin.m_Texture.m_pBuffer = csrPixelBufferFromBitmapFile(ROUND_TEXTURE);
    ApplySkin(2, &g_pRound->m_Skin);
    csrPixelBufferRelease(g_pRound->m_Skin.m_Texture.m_pBuffer);
    g_pRound->m_Skin.m_Texture.m_pBuffer = 0;

    g_pYouLooseMsg->m_Skin.m_Texture.m_pBuffer = csrPixelBufferFromBitmapFile(YOULOOSE_TEXTURE);
    ApplySkin(3, &g_pYouLooseMsg->m_Skin);
    csrPixelBufferRelease(g_pYouLooseMsg->m_Skin.m_Texture.m_pBuffer);
    g_pYouLooseMsg->m_Skin.m_Texture.m_pBuffer = 0;

    g_pYouWonMsg->m_Skin.m_Texture.m_pBuffer = csrPixelBufferFromBitmapFile(YOUWON_TEXTURE);
    ApplySkin(4, &g_pYouWonMsg->m_Skin);
    csrPixelBufferRelease(g_pYouWonMsg->m_Skin.m_Texture.m_pBuffer);
    g_pYouWonMsg->m_Skin.m_Texture.m_pBuffer = 0;

    g_pEqualityMsg->m_Skin.m_Texture.m_pBuffer = csrPixelBufferFromBitmapFile(EQUALITY_TEXTURE);
    ApplySkin(5, &g_pEqualityMsg->m_Skin);
    csrPixelBufferRelease(g_pEqualityMsg->m_Skin.m_Texture.m_pBuffer);
    g_pEqualityMsg->m_Skin.m_Texture.m_pBuffer = 0;

    ClearPlayfield();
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
    int   i;
    int   j;
    float startX;
    float startY;
    float step;
    float length;

    g_ScreenWidth  = (float)view_w;
    g_ScreenHeight = (float)view_h;

    glViewport(0, 0, view_w, view_h);
    CreateViewport((float)view_w, (float)view_h);

    csrMathMin(g_ScreenWidth, g_ScreenHeight, &length);

    step = length / 3.0f;

    startX = (g_ScreenWidth  / 2.0f) - (length / 2.0f);
    startY = (g_ScreenHeight / 2.0f) - (length / 2.0f);

    for (j = 0; j < 3; ++j)
        for (i = 0; i < 3; ++i)
        {
            g_Cells[i][j].m_TouchArea.m_Min.m_X = startX + (i * step);
            g_Cells[i][j].m_TouchArea.m_Min.m_Y = startY + (j * step);
            g_Cells[i][j].m_TouchArea.m_Max.m_X = g_Cells[i][j].m_TouchArea.m_Min.m_X + step;
            g_Cells[i][j].m_TouchArea.m_Max.m_Y = g_Cells[i][j].m_TouchArea.m_Min.m_Y + step;
        }
}
//------------------------------------------------------------------------------
void on_GLES2_Update(float timeStep_sec)
{
    CSR_ArcBall arcball = {0};
    arcball.m_AngleX    = 0.0f;
    arcball.m_AngleY    = (float)M_PI;
    arcball.m_Radius    = 1.0f;
    csrSceneArcBallToMatrix(&arcball, &g_pScene->m_ViewMatrix);

    if (g_IsPlaying == CSR_PL_SkipRendering)
    {
        g_IsPlaying = CSR_PL_Computer;
        return;
    }

    if (g_GameOver)
        switch (HasWin())
        {
            case CSR_PL_Player:
                g_YouWonMatrix.m_Table[3][0] = 0.7f;
                g_YouWonMatrix.m_Table[3][1] = 0.3f;
                return;

            case CSR_PL_Computer:
                g_YouLooseMatrix.m_Table[3][0] = 0.7f;
                g_YouLooseMatrix.m_Table[3][1] = 0.3f;
                return;

            default:
                g_EqualityMatrix.m_Table[3][0] = 0.7f;
                g_EqualityMatrix.m_Table[3][1] = 0.3f;
                return;
        }

    if (g_IsPlaying == CSR_PL_Computer)
    {
        unsigned i;
        unsigned j;
        unsigned count = 0;

        if (g_UseOpening)
            for (j = 0; j < 3; ++j)
                for (i = 0; i < 3; ++i)
                {
                    CSR_Cell* pCell = &g_Cells[i][j];

                    if (pCell->m_Pawn == CSR_PA_None)
                        continue;

                    ++count;
                }

        if (g_UseOpening && count < 2)
            while (!SetPawn(M_Computer_Pawn, rand() % 3, rand() % 3));
        else
        {
            CSR_Cell* pBestCell = 0;

            MiniMax(CSR_PL_Computer, &pBestCell, 0);

            if (pBestCell)
                SetPawn(M_Computer_Pawn, pBestCell->m_X, pBestCell->m_Y);
        }

        g_GameOver  = IsGameOver() || (HasWin() != CSR_PL_None);
        g_IsPlaying = CSR_PL_Player;
    }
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
    int i;
    int j;
    CSR_Vector2 touchPos;

    if (g_GameOver)
    {
        ClearPlayfield();
        return;
    }

    if (g_IsPlaying != CSR_PL_Player)
        return;

    touchPos.m_X = x;
    touchPos.m_Y = y;

    for (j = 0; j < 3; ++j)
        for (i = 0; i < 3; ++i)
            if (csrInsideRect(&touchPos, &g_Cells[i][j].m_TouchArea))
            {
                if (!SetPawn(M_Player_Pawn, (unsigned)i, (unsigned)j))
                    return;

                g_GameOver  = IsGameOver() || (HasWin() != CSR_PL_None);
                g_IsPlaying = CSR_PL_SkipRendering;
                return;
            }

    ClearPlayfield();
}
//------------------------------------------------------------------------------
void on_GLES2_TouchMove(float prev_x, float prev_y, float x, float y)
{}
//------------------------------------------------------------------------------
int main(int argc, char* argv[])
{
    // IMPORTANT: Remplace ce chemin par le chemin absolu réel du dossier contenant ton .c et le dossier Resources/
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

    SDL_Window* window = SDL_CreateWindow("Tic-Tac-Toe", 1920, 1080, SDL_WINDOW_OPENGL | SDL_WINDOW_FULLSCREEN);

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
