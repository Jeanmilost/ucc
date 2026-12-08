/****************************************************************************
 * ==> Software rasterizer (Cxxdroid + SDL3) -------------------------------*
 ****************************************************************************
 * Description : A Quake (MDL) model showing a wizard, the model is drawn   *
 *               entirely with a software rasterizer. OpenGL isn't used     *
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

// SDL3
#include <SDL3/SDL.h>

// compactStar engine
#include "SDK/CSR_Common.h"
#include "SDK/CSR_Vertex.h"
#include "SDK/CSR_Model.h"
#include "SDK/CSR_Mdl.h"
#include "SDK/CSR_Renderer.h"
#include "SDK/CSR_SoftwareRaster.h"

// NOTE the mdl model was extracted from the Quake game package
#define MDL_FILE "Resources/wizard.mdl"

//------------------------------------------------------------------------------
CSR_Matrix4      g_ProjectionMatrix;
CSR_Raster       g_Raster;
CSR_MDL*         g_pModel          = 0;
CSR_PixelBuffer* g_pModelTexture   = 0;
CSR_FrameBuffer* g_pFrameBuffer    = 0;
CSR_DepthBuffer* g_pDepthBuffer    = 0;
float            g_Width           = 0.0f;
float            g_Height          = 0.0f;
const float      g_zNear           = 1.0f;
const float      g_zFar            = 200.0f;
double           g_TextureLastTime = 0.0;
double           g_ModelLastTime   = 0.0;
double           g_MeshLastTime    = 0.0;
const unsigned   g_FPS             = 10;
size_t           g_AnimIndex       = 0;
size_t           g_TextureIndex    = 0;
size_t           g_ModelIndex      = 0;
size_t           g_MeshIndex       = 0;
SDL_Window*      g_pWindow         = 0;
SDL_Texture*     g_pTexture        = 0;
SDL_Renderer*    g_pRenderer       = 0;
//------------------------------------------------------------------------------
void OnApplySkin(size_t index, const CSR_Skin* pSkin, int* pCanRelease)
{
    if (pCanRelease)
        *pCanRelease = 1;

    if (!pSkin || !pSkin->m_Texture.m_pBuffer)
        return;

    if (g_pModelTexture)
        csrPixelBufferRelease(g_pModelTexture);

    g_pModelTexture = (CSR_PixelBuffer*)malloc(sizeof(CSR_PixelBuffer));
    memcpy(g_pModelTexture, pSkin->m_Texture.m_pBuffer, sizeof(CSR_PixelBuffer));

    g_pModelTexture->m_pData = (unsigned char*)malloc(pSkin->m_Texture.m_pBuffer->m_DataLength);
    memcpy(g_pModelTexture->m_pData,
           pSkin->m_Texture.m_pBuffer->m_pData,
           pSkin->m_Texture.m_pBuffer->m_DataLength);
}
//------------------------------------------------------------------------------
void OnApplyFragmentShader(const CSR_Matrix4*  pMatrix,
                           const CSR_Polygon3* pPolygon,
                           const CSR_Vector2*  pST,
                           const CSR_Vector3*  pSampler,
                                 float         z,
                                 CSR_Color*    pColor)
{
    float  stX;
    float  stY;
    size_t x;
    size_t y;
    size_t line;

    if (!g_pModelTexture)
        return;

    csrMathClamp(pST->m_X, 0.0f, 1.0f, &stX);
    csrMathClamp(pST->m_Y, 0.0f, 1.0f, &stY);

    x    = (size_t)(stX * (float)(g_pModelTexture->m_Width  - 1));
    y    = (size_t)(stY * (float)(g_pModelTexture->m_Height - 1));
    line = g_pModelTexture->m_Width * g_pModelTexture->m_BytePerPixel;

    const size_t index = (y * line) + (x * g_pModelTexture->m_BytePerPixel);

    pColor->m_R = (float)(((unsigned char*)(g_pModelTexture->m_pData))[index])     / 255.0f;
    pColor->m_G = (float)(((unsigned char*)(g_pModelTexture->m_pData))[index + 1]) / 255.0f;
    pColor->m_B = (float)(((unsigned char*)(g_pModelTexture->m_pData))[index + 2]) / 255.0f;
    pColor->m_A = 1.0f;
}
//------------------------------------------------------------------------------
int InitSDL(int width, int height)
{
    g_Width  = (float)width;
    g_Height = (float)height;

    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS))
    {
        printf("Error while SDL was initialized: %s\n", SDL_GetError());
        return 0;
    }

    g_pWindow = SDL_CreateWindow("CSR_software_rasterizer",
                                 width,
                                 height,
                                 SDL_WINDOW_FULLSCREEN);

    if (!g_pWindow)
    {
        printf("Error while SDL window was created: %s\n", SDL_GetError());
        SDL_Quit();
        return 0;
    }

    g_pRenderer = SDL_CreateRenderer(g_pWindow, NULL);

    if (!g_pRenderer)
    {
        SDL_DestroyWindow(g_pWindow);
        printf("Error while SDL renderer was created: %s\n", SDL_GetError());
        SDL_Quit();
        return 0;
    }

    g_pTexture = SDL_CreateTexture(g_pRenderer,
                                   SDL_PIXELFORMAT_ABGR8888,
                                   SDL_TEXTUREACCESS_STREAMING,
                                   width,
                                   height);

    if (!g_pTexture)
    {
        SDL_DestroyRenderer(g_pRenderer);
        SDL_DestroyWindow(g_pWindow);
        printf("Error while SDL target texture was created: %s\n", SDL_GetError());
        SDL_Quit();
        return 0;
    }

    return 1;
}
//------------------------------------------------------------------------------
void ShutdownSDL()
{
    SDL_DestroyTexture(g_pTexture);
    SDL_DestroyRenderer(g_pRenderer);
    SDL_DestroyWindow(g_pWindow);
    SDL_Quit();
}
//------------------------------------------------------------------------------
void CreatePerspectiveMatrix(float w, float h)
{
    const float fov    = 45.0f;
    const float aspect = w / h;

    csrMat4Perspective(fov, aspect, g_zNear, g_zFar, &g_ProjectionMatrix);
}
//------------------------------------------------------------------------------
int OnInit(int width, int height)
{
    CSR_VertexFormat  vertexFormat;
    CSR_VertexCulling vertexCulling;

    if (!InitSDL(width, height))
        return 0;

    CreatePerspectiveMatrix((float)width, (float)height);

    csrRasterInit(&g_Raster);
    g_pFrameBuffer = csrFrameBufferCreate((size_t)width, (size_t)height);
    g_pDepthBuffer = csrDepthBufferCreate((size_t)width, (size_t)height);

    vertexFormat.m_HasNormal         = 0;
    vertexFormat.m_HasTexCoords      = 1;
    vertexFormat.m_HasPerVertexColor = 0;

    vertexCulling.m_Type = CSR_CT_Back;
    vertexCulling.m_Face = CSR_CF_CW;

    g_pModel = csrMDLOpen(MDL_FILE, 0, &vertexFormat, &vertexCulling, 0, 0, OnApplySkin, 0);

    return 1;
}
//------------------------------------------------------------------------------
void OnRelease()
{
    if (g_pModelTexture)
        csrPixelBufferRelease(g_pModelTexture);

    csrMDLRelease(g_pModel, 0);
    g_pModel = 0;

    csrFrameBufferRelease(g_pFrameBuffer);
    csrDepthBufferRelease(g_pDepthBuffer);

    ShutdownSDL();
}
//------------------------------------------------------------------------------
void OnUpdate(float elapsedTime)
{
    csrMDLUpdateIndex(g_pModel,
                      g_FPS,
                      g_AnimIndex,
                     &g_TextureIndex,
                     &g_ModelIndex,
                     &g_MeshIndex,
                     &g_TextureLastTime,
                     &g_ModelLastTime,
                     &g_MeshLastTime,
                      elapsedTime);
}
//------------------------------------------------------------------------------
void OnRender()
{
    CSR_Vector3 t;
    CSR_Vector3 axis;
    CSR_Vector3 factor;
    CSR_Matrix4 translateMatrix;
    CSR_Matrix4 rotateMatrixX;
    CSR_Matrix4 rotateMatrixY;
    CSR_Matrix4 scaleMatrix;
    CSR_Matrix4 combinedMatrixLevel1;
    CSR_Matrix4 combinedMatrixLevel2;
    CSR_Matrix4 modelViewMatrix;
    CSR_Matrix4 matrix;
    CSR_Pixel   pixel;
    CSR_Mesh*   pMesh;
    float       angle;

    pixel.m_R = 0;
    pixel.m_G = 0;
    pixel.m_B = 0;
    pixel.m_A = 255;

    csrFrameBufferClear(g_pFrameBuffer, &pixel);
    csrDepthBufferClear(g_pDepthBuffer, g_zFar);

    t.m_X =  0.0f;
    t.m_Y =  0.0f;
    t.m_Z = -150.0f;
    csrMat4Translate(&t, &translateMatrix);

    axis.m_X = 1.0f;
    axis.m_Y = 0.0f;
    axis.m_Z = 0.0f;
    angle    = (float)M_PI * 0.5f;
    csrMat4Rotate(angle, &axis, &rotateMatrixX);

    axis.m_X = 0.0f;
    axis.m_Y = 1.0f;
    axis.m_Z = 0.0f;
    angle    = (float)M_PI * 0.25f;
    csrMat4Rotate(angle, &axis, &rotateMatrixY);

    factor.m_X = 0.5f;
    factor.m_Y = 0.5f;
    factor.m_Z = 0.5f;
    csrMat4Scale(&factor, &scaleMatrix);

    csrMat4Multiply(&scaleMatrix,          &rotateMatrixX,   &combinedMatrixLevel1);
    csrMat4Multiply(&combinedMatrixLevel1, &rotateMatrixY,   &combinedMatrixLevel2);
    csrMat4Multiply(&combinedMatrixLevel2, &translateMatrix, &modelViewMatrix);

    csrMat4Multiply(&modelViewMatrix, &g_ProjectionMatrix, &matrix);

    pMesh = csrMDLGetMesh(g_pModel, g_ModelIndex, g_MeshIndex);

    if (!pMesh)
        return;

    csrRasterDraw(&matrix,
                   g_zNear,
                   g_zFar,
                   pMesh->m_pVB,
                  &g_Raster,
                   g_pFrameBuffer,
                   g_pDepthBuffer,
                   0,
                   OnApplyFragmentShader);

    // Copie rapide du framebuffer logiciel vers la texture SDL3
    SDL_UpdateTexture(g_pTexture,
                      NULL,
                      g_pFrameBuffer->m_pPixel,
                      (int)(g_pFrameBuffer->m_Width * sizeof(CSR_Pixel)));

    SDL_RenderClear(g_pRenderer);
    SDL_RenderTexture(g_pRenderer, g_pTexture, NULL, NULL);
    SDL_RenderPresent(g_pRenderer);
}
//------------------------------------------------------------------------------
int main(int argc, char* argv[])
{
    chdir("/storage/emulated/0/Documents/Devel/CompactStar Engine");

    const float ratio = 320.0f / 480.0f;

    if (!OnInit(640, (int)(640.0f * ratio)))
        return 1;

    int    running  = 1;
    Uint64 lastTime = SDL_GetTicks();

    while (running)
    {
        SDL_Event event;

        while (SDL_PollEvent(&event))
            if (event.type == SDL_EVENT_QUIT)
                running = 0;

        Uint64 now = SDL_GetTicks();
        float  dt  = (float)(now - lastTime) / 1000.0f;
        lastTime   = now;

        if (dt > 0.1f)
            dt = 0.1f;

        OnUpdate(dt);
        OnRender();
    }

    OnRelease();
    return 0;
}
//------------------------------------------------------------------------------
