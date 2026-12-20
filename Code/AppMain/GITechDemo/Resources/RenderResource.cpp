/*=============================================================================
 * This file is part of the "GITechDemo" application
 * Copyright (C) Iftode Bogdan-Marius <iftode.bogdan@gmail.com>
 *
 *      File:   RenderResource.cpp
 *      Author: Bogdan Iftode
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see <http://www.gnu.org/licenses/>.
=============================================================================*/

#include "stdafx.h"

#include <Synesthesia3D/Renderer.h>
#include <Synesthesia3D/ShaderProgram.h>
#include <Synesthesia3D/ShaderInput.h>
#include <Synesthesia3D/RenderTarget.h>
#include <Synesthesia3D/ResourceManager.h>
#include <Synesthesia3D/Texture.h>
#include <Synesthesia3D/Profiler.h>
using namespace Synesthesia3D;

#include <Synesthesia3D/utils/Hash.h>

#include "Framework.h"
using namespace AppFramework;

#include "RenderResource.h"
using namespace GITechDemoApp;

#include "AppResources.h"

// Moved to AppResources.cpp until the issue with the static initialization fiasco is resolved
//vector<RenderResource*> RenderResource::ms_arrResources;

namespace GITechDemoApp
{
    std::vector<Vec2i> RenderTarget::ms_vActiveRenderTargetSizeInv;

    const char* const RenderResource::ms_ResourceTypeMap[] = {
        "",
        "Model",
        "Shader",
        "Shader constant",
        "Texture",
        "Render target",
        "PBR material"
    };

    RenderResource::RenderResource(const char* filePath, ResourceType resType)
        : szDesc(filePath)
        , eResType(resType)
    {
        ThreadSafeList<RenderResource*>::Writer tRenderResourceListWriter = RenderResource::GetResourceList().GetWriter();
        vector<RenderResource*>& arrRenderResourceList = tRenderResourceListWriter.GetList();
        nId = (unsigned int)arrRenderResourceList.size();
        arrRenderResourceList.push_back(this);
    }

    RenderResource::~RenderResource()
    {

    }

    const bool RenderResource::Init()
    {
        bool expected = false;
        const bool exchanged = bHasStartedInitialization.compare_exchange_strong(expected, true);

        if (!exchanged)
            return false;

        return true;
    }

    void RenderResource::Free()
    {
        bIsInitialized = false;
    }

    void RenderResource::InitAllResources()
    {
        cout << "Start initializing resources" << endl;
        cout << endl;
        InitAllModels();
        cout << endl;
        InitAllTextures();
        cout << endl;
        InitAllShaders();
        cout << endl;
        InitAllRenderTargets();
        cout << endl;
        cout << "Done initializing resources" << endl;
    }

    void RenderResource::InitAllResourcesOfType(const ResourceType type)
    {
        vector<RenderResource*> arrInitList;

        {
            ThreadSafeList<RenderResource*>::Reader tRenderResourceListReader = GetResourceList().GetReader();
            const vector<RenderResource*>& arrRenderResourceList = tRenderResourceListReader.GetList();

            for (unsigned int i = 0; i < arrRenderResourceList.size(); i++)
                if (arrRenderResourceList[i]->eResType == type)
                    arrInitList.push_back(arrRenderResourceList[i]);
        }

        for (unsigned int i = 0; i < arrInitList.size(); i++)
        {
            arrInitList[i]->Init();
        }
    }

    void RenderResource::InitAllModels()
    {
        InitAllResourcesOfType(RES_MODEL);
    }

    void RenderResource::InitAllTextures()
    {
        InitAllResourcesOfType(RES_TEXTURE);
    }

    void RenderResource::InitAllShaders()
    {
        InitAllResourcesOfType(RES_SHADER);
    }

    void RenderResource::InitAllRenderTargets()
    {
        InitAllResourcesOfType(RES_RENDERTARGET);
    }

    void RenderResource::InitAllPBRMaterials()
    {
        InitAllResourcesOfType(RES_PBR_MATERIAL);
    }

    void RenderResource::FreeAll()
    {
        vector<RenderResource*> arrFreeList;

        {
            ThreadSafeList<RenderResource*>::Reader tRenderResourceListReader = GetResourceList().GetReader();
            const vector<RenderResource*>& arrRenderResourceList = tRenderResourceListReader.GetList();

            for (unsigned int i = 0; i < arrRenderResourceList.size(); i++)
                if (arrRenderResourceList[i]->eResType != RES_SHADER_CONSTANT)
                    arrFreeList.push_back(arrRenderResourceList[i]);
        }

        for (unsigned int i = 0; i < arrFreeList.size(); i++)
        {
            arrFreeList[i]->Free();
        }
    }

    const unsigned int RenderResource::GetResourceCountByType(const ResourceType type)
    {
        unsigned int count = 0;

        ThreadSafeList<RenderResource*>::Reader tRenderResourceListReader = GetResourceList().GetReader();
        const vector<RenderResource*>& arrRenderResourceList = tRenderResourceListReader.GetList();

        for (unsigned int i = 0; i < arrRenderResourceList.size(); i++)
        {
            if (arrRenderResourceList[i]->eResType == type)
            {
                count++;
            }
        }

        return count;
    }

    Shader::Shader(const char* filePath)
        : RenderResource(filePath, RES_SHADER)
        , pVertexShaderProg(nullptr)
        , pPixelShaderProg(nullptr)
        , pVertexShaderInput(nullptr)
        , pPixelShaderInput(nullptr)
        , nVertexShaderProgIdx(~0u)
        , nPixelShaderProgIdx(~0u)
        , nVertexShaderInputIdx(~0u)
        , nPixelShaderInputIdx(~0u)
    {}

    const bool Shader::Init()
    {
        Renderer* RenderContext = Renderer::GetInstance();
        ResourceManager* ResMgr = RenderContext ? RenderContext->GetResourceManager() : nullptr;

        if (!RenderContext || !ResMgr)
            return false;

        if (RenderResource::Init())
        {
            nVertexShaderProgIdx = ResMgr->CreateShaderProgram(szDesc.c_str(), SPT_VERTEX);
            pVertexShaderProg = ResMgr->GetShaderProgram(nVertexShaderProgIdx);
            nPixelShaderProgIdx = ResMgr->CreateShaderProgram(szDesc.c_str(), SPT_PIXEL);
            pPixelShaderProg = ResMgr->GetShaderProgram(nPixelShaderProgIdx);

            nVertexShaderInputIdx = ResMgr->CreateShaderInput(pVertexShaderProg);
            pVertexShaderInput = ResMgr->GetShaderInput(nVertexShaderInputIdx);
            nPixelShaderInputIdx = ResMgr->CreateShaderInput(pPixelShaderProg);
            pPixelShaderInput = ResMgr->GetShaderInput(nPixelShaderInputIdx);

            for (int spt = SPT_NONE; spt < SPT_MAX; spt++)
            {
                const ShaderInput* shdInput = nullptr;

                switch (spt)
                {
                case SPT_VERTEX:
                    shdInput = pVertexShaderInput;
                    break;
                case SPT_PIXEL:
                    shdInput = pPixelShaderInput;
                    break;
                default:
                    continue;
                }

                for (unsigned int i = 0; i < shdInput->GetInputCount(); i++)
                {
                    const ShaderInputDesc& desc = shdInput->GetInputDesc(i);

                    ThreadSafeList<RenderResource*>::Reader tRenderResourceListReader = GetResourceList().GetReader();
                    const vector<RenderResource*>& arrRenderResourceList = tRenderResourceListReader.GetList();
                    for (unsigned int j = 0; j < arrRenderResourceList.size(); j++)
                    {
                        if (arrRenderResourceList[j]->GetResourceType() == RES_SHADER_CONSTANT)
                        {
                            const char* const constName = arrRenderResourceList[j]->GetDesc();
                            if (desc.nNameHash == S3DHASH(constName))
                            {
                                ShaderConstantInstance constInst;
                                constInst.pShaderConstantTemplate = arrRenderResourceList[j];
                                constInst.nShaderConstantHandle = i;
                                constInst.eShaderType = (ShaderProgramType)spt;
                                constInst.eConstantType = desc.eInputType;
                                constInst.nNumRows = desc.nRows;
                                constInst.nNumColumns = desc.nColumns;
                                constInst.nNumArrayElem = desc.nArrayElements;

                                arrConstantList.push_back(constInst);
                            }
                        }
                    }
                }
            }
            /*
            {
                ListReader RenderResourceListReader;
                const vector<RenderResource*>& RenderResourceList = RenderResourceListReader.GetResourceList();

                for (unsigned int i = 0; i < RenderResourceList.size(); i++)
                {
                    if (RenderResourceList[i]->GetResourceType() == RES_SHADER_CONSTANT)
                    {
                        for (int spt = SPT_VERTEX; spt < SPT_MAX; spt++)
                        {
                            ShaderInput* shdInput = nullptr;

                            switch (spt)
                            {
                            case SPT_VERTEX:
                                shdInput = pVertexShaderInput;
                                break;
                            case SPT_PIXEL:
                                shdInput = pPixelShaderInput;
                                break;
                            default:
                                assert(0);
                            }

                            unsigned int handle;
                            shdInput->GetInputHandleByName(((ShaderConstantTemplate<void*>*)RenderResourceList[i])->GetName(), handle);

                            if (handle != ~0u)
                            {
                                const ShaderInputDesc& desc = shdInput->GetInputDesc(handle);
                                ShaderConstantInstance constInst;

                                constInst.pShaderConstantTemplate = RenderResourceList[i];
                                constInst.nShaderConstantHandle = handle;
                                constInst.eShaderType = (ShaderProgramType)spt;
                                constInst.eConstantType = desc.eInputType;
                                constInst.nNumRows = desc.nRows;
                                constInst.nNumColumns = desc.nColumns;
                                constInst.nNumArrayElem = desc.nArrayElements;

                                arrConstantList.push_back(constInst);
                            }
                        }
                    }
                }
            }*/

            bIsInitialized = true;
            return true;
        }

        return false;
    }

    void Shader::Free()
    {
        Renderer* RenderContext = Renderer::GetInstance();
        ResourceManager* ResMgr = RenderContext ? RenderContext->GetResourceManager() : nullptr;

        if (!RenderContext || !ResMgr)
            return;

        RenderResource::Free();

        if (ResMgr)
        {
            ResMgr->ReleaseShaderInput(nPixelShaderInputIdx);
            ResMgr->ReleaseShaderInput(nVertexShaderInputIdx);
            ResMgr->ReleaseShaderProgram(nPixelShaderProgIdx);
            ResMgr->ReleaseShaderProgram(nVertexShaderProgIdx);
        }

        nPixelShaderInputIdx = ~0u;
        pPixelShaderInput = nullptr;

        nVertexShaderInputIdx = ~0u;
        pVertexShaderInput = nullptr;

        nPixelShaderProgIdx = ~0u;
        pPixelShaderProg = nullptr;

        nVertexShaderProgIdx = ~0u;
        pVertexShaderProg = nullptr;

        arrConstantList.clear();
    }

    template<typename T, unsigned int ROWS>
    void SetMatrixHelper(
        ShaderInput* const shdInput,
        const unsigned int handle,
        const unsigned int columns,
        const T* const data)
    {
        switch (columns)
        {
        case 1:
            shdInput->SetMatrixArray<T, ROWS, 1>(handle, (Matrix<T, ROWS, 1>*)data);
            break;
        case 2:
            shdInput->SetMatrixArray<T, ROWS, 2>(handle, (Matrix<T, ROWS, 2>*)data);
            break;
        case 3:
            shdInput->SetMatrixArray<T, ROWS, 3>(handle, (Matrix<T, ROWS, 3>*)data);
            break;
        case 4:
            shdInput->SetMatrixArray<T, ROWS, 4>(handle, (Matrix<T, ROWS, 4>*)data);
            break;
        default:
            assert(false);
        }
    }

    void Shader::Enable()
    {
        PUSH_PROFILE_MARKER(szDesc.c_str());

        CommitShaderInputsInternal();

        pVertexShaderProg->Enable(pVertexShaderInput);
        pPixelShaderProg->Enable(pPixelShaderInput);
    }

    void Shader::CommitShaderInputs()
    {
        CommitShaderInputsInternal();
        pVertexShaderProg->CommitShaderInput(pVertexShaderInput);
        pPixelShaderProg->CommitShaderInput(pPixelShaderInput);
    }

    void Shader::CommitShaderInputsInternal()
    {
        PUSH_PROFILE_MARKER((szDesc + " - CommitShaderInputs()").c_str());

        for (unsigned int i = 0; i < arrConstantList.size(); i++)
        {
            ShaderInput* shdInput = nullptr;

            switch (arrConstantList[i].eShaderType)
            {
            case SPT_VERTEX:
                shdInput = pVertexShaderInput;
                break;
            case SPT_PIXEL:
                shdInput = pPixelShaderInput;
                break;
            default:
                assert(false);
            }

            switch (arrConstantList[i].eConstantType)
            {
            case IT_STRUCT:
            {
                const void* const structAddr = &((ShaderConstantTemplate<void*>*)arrConstantList[i].pShaderConstantTemplate)->GetCurrentValue();
                shdInput->SetStructArray(arrConstantList[i].nShaderConstantHandle, structAddr);
                break;
            }
            case IT_BOOL:
                if (arrConstantList[i].nNumArrayElem > 1)
                    switch (arrConstantList[i].nNumRows)
                    {
                    case 1:
                        shdInput->SetBoolArray(
                            arrConstantList[i].nShaderConstantHandle,
                            ((ShaderConstantTemplate<bool*>*)arrConstantList[i].pShaderConstantTemplate)->GetCurrentValue());
                        break;
                    case 2:
                        SetMatrixHelper<bool, 2>(
                            shdInput,
                            arrConstantList[i].nShaderConstantHandle,
                            arrConstantList[i].nNumColumns,
                            ((ShaderConstantTemplate<bool*>*)arrConstantList[i].pShaderConstantTemplate)->GetCurrentValue());
                        break;
                    case 3:
                        SetMatrixHelper<bool, 3>(
                            shdInput,
                            arrConstantList[i].nShaderConstantHandle,
                            arrConstantList[i].nNumColumns,
                            ((ShaderConstantTemplate<bool*>*)arrConstantList[i].pShaderConstantTemplate)->GetCurrentValue());
                        break;
                    case 4:
                        SetMatrixHelper<bool, 4>(
                            shdInput,
                            arrConstantList[i].nShaderConstantHandle,
                            arrConstantList[i].nNumColumns,
                            ((ShaderConstantTemplate<bool*>*)arrConstantList[i].pShaderConstantTemplate)->GetCurrentValue());
                        break;
                    default:
                        assert(false);
                    }
                else
                    switch (arrConstantList[i].nNumRows)
                    {
                    case 1:
                        shdInput->SetBoolArray(
                            arrConstantList[i].nShaderConstantHandle,
                            &((ShaderConstantTemplate<bool>*)arrConstantList[i].pShaderConstantTemplate)->GetCurrentValue());
                        break;
                    case 2:
                        SetMatrixHelper<bool, 2>(
                            shdInput,
                            arrConstantList[i].nShaderConstantHandle,
                            arrConstantList[i].nNumColumns,
                            &((ShaderConstantTemplate<bool>*)arrConstantList[i].pShaderConstantTemplate)->GetCurrentValue());
                        break;
                    case 3:
                        SetMatrixHelper<bool, 3>(
                            shdInput,
                            arrConstantList[i].nShaderConstantHandle,
                            arrConstantList[i].nNumColumns,
                            &((ShaderConstantTemplate<bool>*)arrConstantList[i].pShaderConstantTemplate)->GetCurrentValue());
                        break;
                    case 4:
                        SetMatrixHelper<bool, 4>(
                            shdInput,
                            arrConstantList[i].nShaderConstantHandle,
                            arrConstantList[i].nNumColumns,
                            &((ShaderConstantTemplate<bool>*)arrConstantList[i].pShaderConstantTemplate)->GetCurrentValue());
                        break;
                    default:
                        assert(false);
                    }
                break;
            case IT_FLOAT:
                if (arrConstantList[i].nNumArrayElem > 1)
                    switch (arrConstantList[i].nNumRows)
                    {
                    case 1:
                        shdInput->SetFloatArray(
                            arrConstantList[i].nShaderConstantHandle,
                            ((ShaderConstantTemplate<float*>*)arrConstantList[i].pShaderConstantTemplate)->GetCurrentValue());
                        break;
                    case 2:
                        SetMatrixHelper<float, 2>(
                            shdInput,
                            arrConstantList[i].nShaderConstantHandle,
                            arrConstantList[i].nNumColumns,
                            ((ShaderConstantTemplate<float*>*)arrConstantList[i].pShaderConstantTemplate)->GetCurrentValue());
                        break;
                    case 3:
                        SetMatrixHelper<float, 3>(
                            shdInput,
                            arrConstantList[i].nShaderConstantHandle,
                            arrConstantList[i].nNumColumns,
                            ((ShaderConstantTemplate<float*>*)arrConstantList[i].pShaderConstantTemplate)->GetCurrentValue());
                        break;
                    case 4:
                        SetMatrixHelper<float, 4>(
                            shdInput,
                            arrConstantList[i].nShaderConstantHandle,
                            arrConstantList[i].nNumColumns,
                            ((ShaderConstantTemplate<float*>*)arrConstantList[i].pShaderConstantTemplate)->GetCurrentValue());
                        break;
                    default:
                        assert(false);
                    }
                else
                    switch (arrConstantList[i].nNumRows)
                    {
                    case 1:
                        shdInput->SetFloatArray(
                            arrConstantList[i].nShaderConstantHandle,
                            &((ShaderConstantTemplate<float>*)arrConstantList[i].pShaderConstantTemplate)->GetCurrentValue());
                        break;
                    case 2:
                        SetMatrixHelper<float, 2>(
                            shdInput,
                            arrConstantList[i].nShaderConstantHandle,
                            arrConstantList[i].nNumColumns,
                            &((ShaderConstantTemplate<float>*)arrConstantList[i].pShaderConstantTemplate)->GetCurrentValue());
                        break;
                    case 3:
                        SetMatrixHelper<float, 3>(
                            shdInput,
                            arrConstantList[i].nShaderConstantHandle,
                            arrConstantList[i].nNumColumns,
                            &((ShaderConstantTemplate<float>*)arrConstantList[i].pShaderConstantTemplate)->GetCurrentValue());
                        break;
                    case 4:
                        SetMatrixHelper<float, 4>(
                            shdInput,
                            arrConstantList[i].nShaderConstantHandle,
                            arrConstantList[i].nNumColumns,
                            &((ShaderConstantTemplate<float>*)arrConstantList[i].pShaderConstantTemplate)->GetCurrentValue());
                        break;
                    default:
                        assert(false);
                    }
                break;
            case IT_INT:
                if (arrConstantList[i].nNumArrayElem > 1)
                    switch (arrConstantList[i].nNumRows)
                    {
                    case 1:
                        shdInput->SetIntArray(
                            arrConstantList[i].nShaderConstantHandle,
                            ((ShaderConstantTemplate<int*>*)arrConstantList[i].pShaderConstantTemplate)->GetCurrentValue());
                        break;
                    case 2:
                        SetMatrixHelper<int, 2>(
                            shdInput,
                            arrConstantList[i].nShaderConstantHandle,
                            arrConstantList[i].nNumColumns,
                            ((ShaderConstantTemplate<int*>*)arrConstantList[i].pShaderConstantTemplate)->GetCurrentValue());
                        break;
                    case 3:
                        SetMatrixHelper<int, 3>(
                            shdInput,
                            arrConstantList[i].nShaderConstantHandle,
                            arrConstantList[i].nNumColumns,
                            ((ShaderConstantTemplate<int*>*)arrConstantList[i].pShaderConstantTemplate)->GetCurrentValue());
                        break;
                    case 4:
                        SetMatrixHelper<int, 4>(
                            shdInput,
                            arrConstantList[i].nShaderConstantHandle,
                            arrConstantList[i].nNumColumns,
                            ((ShaderConstantTemplate<int*>*)arrConstantList[i].pShaderConstantTemplate)->GetCurrentValue());
                        break;
                    default:
                        assert(false);
                    }
                else
                    switch (arrConstantList[i].nNumRows)
                    {
                    case 1:
                        shdInput->SetIntArray(
                            arrConstantList[i].nShaderConstantHandle,
                            &((ShaderConstantTemplate<int>*)arrConstantList[i].pShaderConstantTemplate)->GetCurrentValue());
                        break;
                    case 2:
                        SetMatrixHelper<int, 2>(
                            shdInput,
                            arrConstantList[i].nShaderConstantHandle,
                            arrConstantList[i].nNumColumns,
                            &((ShaderConstantTemplate<int>*)arrConstantList[i].pShaderConstantTemplate)->GetCurrentValue());
                        break;
                    case 3:
                        SetMatrixHelper<int, 3>(
                            shdInput,
                            arrConstantList[i].nShaderConstantHandle,
                            arrConstantList[i].nNumColumns,
                            &((ShaderConstantTemplate<int>*)arrConstantList[i].pShaderConstantTemplate)->GetCurrentValue());
                        break;
                    case 4:
                        SetMatrixHelper<int, 4>(
                            shdInput,
                            arrConstantList[i].nShaderConstantHandle,
                            arrConstantList[i].nNumColumns,
                            &((ShaderConstantTemplate<int>*)arrConstantList[i].pShaderConstantTemplate)->GetCurrentValue());
                        break;
                    default:
                        assert(false);
                    }
                break;
            case IT_SAMPLER:
            case IT_SAMPLER1D:
            case IT_SAMPLER2D:
            case IT_SAMPLER3D:
            case IT_SAMPLERCUBE:
                shdInput->SetTexture(
                    arrConstantList[i].nShaderConstantHandle,
                    ((ShaderConstantTemplate<unsigned int>*)arrConstantList[i].pShaderConstantTemplate)->GetCurrentValue());
                break;
            default:
                assert(false);
            }
        }

        POP_PROFILE_MARKER();
    }

    void Shader::Disable()
    {
        pVertexShaderProg->Disable();
        pPixelShaderProg->Disable();

        POP_PROFILE_MARKER();
    }

    Model::Model(const char* filePath)
        : RenderResource(filePath, RES_MODEL)
        , pModel(nullptr)
        , nModelIdx(~0u)
    {}

    Model::~Model()
    {
        for (unsigned int i = 0; i < TextureList.size(); i++)
        {
            ThreadSafeList<RenderResource*>::Writer tRenderResourceListWriter = GetResourceList().GetWriter();
            vector<RenderResource*>& arrRenderResourceList = tRenderResourceListWriter.GetList();
            arrRenderResourceList[TextureList[i]->nId] = nullptr;
            delete TextureList[i];
        }

        TextureList.clear();
    }

    const bool Model::Init()
    {
        Renderer* RenderContext = Renderer::GetInstance();
        ResourceManager* ResMgr = RenderContext ? RenderContext->GetResourceManager() : nullptr;

        if (!RenderContext || !ResMgr)
            return false;

        if (RenderResource::Init())
        {
            nModelIdx = ResMgr->CreateModel(szDesc.c_str());
            pModel = ResMgr->GetModel(nModelIdx);

            for (unsigned int tt = Synesthesia3D::Model::TextureDesc::TT_NONE; tt < Synesthesia3D::Model::TextureDesc::TT_UNKNOWN; tt++)
                TextureLUT[tt].resize(pModel->arrMaterial.size(), -1);

            // Populate the TextureList
            for (unsigned int i = 0; i < pModel->arrMaterial.size(); i++)
            {
                for (unsigned int j = 0; j < pModel->arrMaterial[i]->arrTexture.size(); j++)
                {
                    size_t found = szDesc.find_last_of("/\\");
                    string filePath = (found ? szDesc.substr(0, found + 1) : "") + pModel->arrMaterial[i]->arrTexture[j]->szFilePath;

                    const unsigned int offset = (unsigned int)filePath.rfind('.');
                    if (offset != string::npos)
                        filePath.replace(offset, UINT_MAX, ".s3dtex");

                    unsigned int texIdx = -1;
                    texIdx = ResMgr->FindTexture(filePath.c_str());
                    if (texIdx == -1)
                    {
                        bool bDuplicateFound = false;
                        for (unsigned int k = 0; k < TextureList.size(); k++)
                        {
                            if (TextureList[k]->GetFilePath() == filePath)
                            {
                                bDuplicateFound = true;
                                break;
                            }
                        }

                        if (!bDuplicateFound)
                            TextureList.push_back(new Texture(filePath.c_str()));
                    }
                }
            }

            // Initialize the textures later, so as to allow other threads
            // to maybe pick some of them up while populating TextureList.
            for (unsigned int i = 0; i < TextureList.size(); i++)
            {
                TextureList[i]->Init();
            }

            for (unsigned int i = 0; i < pModel->arrMaterial.size(); i++)
            {
                for (unsigned int j = 0; j < pModel->arrMaterial[i]->arrTexture.size(); j++)
                {
                    size_t found = szDesc.find_last_of("/\\");
                    string filePath = (found ? szDesc.substr(0, found + 1) : "") + pModel->arrMaterial[i]->arrTexture[j]->szFilePath;

                    const unsigned int offset = (unsigned int)filePath.rfind('.');
                    if (offset != string::npos)
                        filePath.replace(offset, UINT_MAX, ".s3dtex");

                    unsigned int texIdx = -1;
                    //texIdx = ResMgr->FindTexture(filePath.c_str());
                    for (unsigned int k = 0; k < TextureList.size(); k++)
                    {
                        if (TextureList[k]->GetFilePath() == filePath)
                        {
                            /*bool bGotLockOnTex = false;
                            do
                            {
                                if (TextureList[k]->TryLockRes())
                                {
                                    texIdx = TextureList[k]->GetTextureIndex();
                                    bGotLockOnTex = true;
                                    break;
                                }
                                else
                                {
                                    texIdx = TextureList[k]->GetTextureIndex();
                                    Framework::GetInstance()->Sleep(1);
                                }
                            } while (texIdx == ~0u);

                            // This should never happen, but for extra safety, in case this texture
                            // was locked by another thread when we tried to Init() it above,
                            // and somehow it still isn't initialized after being unlocked:
                            if (texIdx == ~0u && bGotLockOnTex)
                            {
                                TextureList[k]->Init();
                                TextureList[k]->UnlockRes();
                                bGotLockOnTex = false;
                            }*/
                            TextureList[k]->WaitUntilInitialized();
                            texIdx = TextureList[k]->GetTextureIndex();
                            assert(texIdx != ~0u);
                            break;
                        }
                    }
                    assert(texIdx != -1);

                    if (texIdx != -1)
                    {
                        Synesthesia3D::Texture* tex = ResMgr->GetTexture(texIdx);

                        // Diffuse albedo texture
                        if (pModel->arrMaterial[i]->arrTexture[j]->eTexType == Synesthesia3D::Model::TextureDesc::TT_DIFFUSE)
                        {
                            tex->SetAnisotropy(/*MAX_ANISOTROPY*/ 1u);
                            tex->SetFilter(SF_MIN_MAG_LINEAR_MIP_LINEAR);

                            // Check note in GBufferPass.cpp about sRGB G-Buffer
                            //tex->SetSRGBEnabled(true);
                        }

                        // Specular power texture
                        if (pModel->arrMaterial[i]->arrTexture[j]->eTexType == Synesthesia3D::Model::TextureDesc::TT_SPECULAR)
                        {
                            tex->SetAnisotropy(1u);
                            tex->SetFilter(SF_MIN_MAG_LINEAR_MIP_LINEAR);
                        }

                        // Normal map
                        if (pModel->arrMaterial[i]->arrTexture[j]->eTexType == Synesthesia3D::Model::TextureDesc::TT_HEIGHT)
                        {
                            tex->SetAnisotropy(1u);
                            tex->SetFilter(SF_MIN_MAG_LINEAR_MIP_LINEAR);
                        }

                        // Material type map (dielectric/metallic)
                        if (pModel->arrMaterial[i]->arrTexture[j]->eTexType == Synesthesia3D::Model::TextureDesc::TT_AMBIENT)
                        {
                            tex->SetAnisotropy(1u);
                            tex->SetFilter(SF_MIN_MAG_LINEAR_MIP_LINEAR);
                        }

                        // Roughness map
                        if (pModel->arrMaterial[i]->arrTexture[j]->eTexType == Synesthesia3D::Model::TextureDesc::TT_SHININESS)
                        {
                            tex->SetAnisotropy(1u);
                            tex->SetFilter(SF_MIN_MAG_LINEAR_MIP_LINEAR);
                        }
                    }

                    assert(TextureLUT[pModel->arrMaterial[i]->arrTexture[j]->eTexType][i] == -1 ||
                        TextureLUT[pModel->arrMaterial[i]->arrTexture[j]->eTexType][i] == texIdx);

                    if (TextureLUT[pModel->arrMaterial[i]->arrTexture[j]->eTexType][i] == -1)
                        TextureLUT[pModel->arrMaterial[i]->arrTexture[j]->eTexType][i] = texIdx;
                }
            }

            bIsInitialized = true;
            return true;
        }

        return false;
    }

    void Model::Free()
    {
        Renderer* RenderContext = Renderer::GetInstance();
        ResourceManager* ResMgr = RenderContext ? RenderContext->GetResourceManager() : nullptr;

        if (!RenderContext || !ResMgr || !bIsInitialized)
            return;

        RenderResource::Free();

        if (ResMgr)
            ResMgr->ReleaseModel(nModelIdx);

        nModelIdx = ~0u;
        pModel = nullptr;

        for (unsigned int i = 0; i < TextureList.size(); i++)
        {
            ThreadSafeList<RenderResource*>::Writer tRenderResourceListWriter = GetResourceList().GetWriter();
            vector<RenderResource*>& arrRenderResourceList = tRenderResourceListWriter.GetList();
            for (unsigned int j = 0; j < arrRenderResourceList.size(); j++)
                if (TextureList[i] == arrRenderResourceList[j])
                {
                    arrRenderResourceList.erase(arrRenderResourceList.begin() + j);
                    j--;
                }
        }

        TextureList.clear();
        for (unsigned int tt = Synesthesia3D::Model::TextureDesc::TT_NONE; tt < Synesthesia3D::Model::TextureDesc::TT_UNKNOWN; tt++)
            TextureLUT[tt].clear();
    }

    Texture::Texture(const char* filePath)
        : RenderResource(filePath, RES_TEXTURE)
        , pTexture(nullptr)
        , nTexIdx(~0u)
    {}

    const bool Texture::Init()
    {
        Renderer* RenderContext = Renderer::GetInstance();
        ResourceManager* ResMgr = RenderContext ? RenderContext->GetResourceManager() : nullptr;

        if (!RenderContext || !ResMgr)
            return false;

        if (RenderResource::Init())
        {
            nTexIdx = ResMgr->CreateTexture(szDesc.c_str());
            if (nTexIdx != ~0u)
                pTexture = ResMgr->GetTexture(nTexIdx);

            assert(nTexIdx != ~0u && pTexture != nullptr);

            bIsInitialized = true;
            return true;
        }

        return false;
    }

    void Texture::Free()
    {
        Renderer* RenderContext = Renderer::GetInstance();
        ResourceManager* ResMgr = RenderContext ? RenderContext->GetResourceManager() : nullptr;

        if (!RenderContext || !ResMgr || !bIsInitialized)
            return;

        RenderResource::Free();

        if (ResMgr)
            ResMgr->ReleaseTexture(nTexIdx);

        nTexIdx = ~0u;
        pTexture = nullptr;
    }

    RenderTarget::RenderTarget(const char* name, const unsigned int targetCount,
        PixelFormat pixelFormatRT0, PixelFormat pixelFormatRT1,
        PixelFormat pixelFormatRT2, PixelFormat pixelFormatRT3,
        const float widthRatio, const float heightRatio,
        PixelFormat depthStencilFormat)
        : RenderResource(name, RES_RENDERTARGET)
        , pRenderTarget(nullptr)
        , nRenderTargetIdx(~0u)
        , nTargetCount(targetCount)
        , ePixelFormatRT0(pixelFormatRT0)
        , ePixelFormatRT1(pixelFormatRT1)
        , ePixelFormatRT2(pixelFormatRT2)
        , ePixelFormatRT3(pixelFormatRT3)
        , nWidth(0)
        , nHeight(0)
        , widthRatio(widthRatio)
        , heightRatio(heightRatio)
        , eDepthStencilFormat(depthStencilFormat)
        , bIsDynamic(true)
    {}

    RenderTarget::RenderTarget(const char* name, const unsigned int targetCount,
        PixelFormat pixelFormatRT0, PixelFormat pixelFormatRT1,
        PixelFormat pixelFormatRT2, PixelFormat pixelFormatRT3,
        const unsigned int width, const unsigned int height,
        PixelFormat depthStencilFormat)
        : RenderResource(name, RES_RENDERTARGET)
        , pRenderTarget(nullptr)
        , nRenderTargetIdx(~0u)
        , nTargetCount(targetCount)
        , ePixelFormatRT0(pixelFormatRT0)
        , ePixelFormatRT1(pixelFormatRT1)
        , ePixelFormatRT2(pixelFormatRT2)
        , ePixelFormatRT3(pixelFormatRT3)
        , nWidth(width)
        , nHeight(width)
        , widthRatio(0)
        , heightRatio(0)
        , eDepthStencilFormat(depthStencilFormat)
        , bIsDynamic(false)
    {}

    const bool RenderTarget::Init()
    {
        Renderer* RenderContext = Renderer::GetInstance();
        ResourceManager* ResMgr = RenderContext ? RenderContext->GetResourceManager() : nullptr;

        if (!RenderContext || !ResMgr)
            return false;

        if (RenderResource::Init())
        {
            if (bIsDynamic)
            {
                nRenderTargetIdx = ResMgr->CreateRenderTarget(nTargetCount,
                    ePixelFormatRT0, ePixelFormatRT1, ePixelFormatRT2, ePixelFormatRT3,
                    widthRatio, heightRatio, false, eDepthStencilFormat != PF_NONE, eDepthStencilFormat);
                pRenderTarget = ResMgr->GetRenderTarget(nRenderTargetIdx);
            }
            else
            {
                nRenderTargetIdx = ResMgr->CreateRenderTarget(nTargetCount,
                    ePixelFormatRT0, ePixelFormatRT1, ePixelFormatRT2, ePixelFormatRT3,
                    nWidth, nHeight, false, eDepthStencilFormat != PF_NONE, eDepthStencilFormat);
                pRenderTarget = ResMgr->GetRenderTarget(nRenderTargetIdx);
            }

            bIsInitialized = true;
            return true;
        }

        return false;
    }

    void RenderTarget::Free()
    {
        Renderer* RenderContext = Renderer::GetInstance();
        ResourceManager* ResMgr = RenderContext ? RenderContext->GetResourceManager() : nullptr;

        if (!RenderContext || !ResMgr || !bIsInitialized)
            return;

        RenderResource::Free();

        if (ResMgr)
            ResMgr->ReleaseRenderTarget(nRenderTargetIdx);

        pRenderTarget = nullptr;
        nRenderTargetIdx = ~0u;
    }

    void RenderTarget::Enable()
    {
        PUSH_PROFILE_MARKER(("Render Target: " + szDesc).c_str());
        pRenderTarget->Enable();
        ms_vActiveRenderTargetSizeInv.push_back(pRenderTarget->GetSize());
        HLSL::UtilsParams->RenderTargetInvSize = Vec2f(1.f / ms_vActiveRenderTargetSizeInv.back()[0], 1.f / ms_vActiveRenderTargetSizeInv.back()[1]);
    }

    void RenderTarget::Disable()
    {
        pRenderTarget->Disable();
        ms_vActiveRenderTargetSizeInv.pop_back();
        Vec2i rtRes = ms_vActiveRenderTargetSizeInv.size() > 0 ? ms_vActiveRenderTargetSizeInv.back() : Renderer::GetInstance()->GetDisplayResolution();
        HLSL::UtilsParams->RenderTargetInvSize = Vec2f(1.f / rtRes[0], 1.f / rtRes[1]);
        POP_PROFILE_MARKER();
    }

    PBRMaterial::PBRMaterial(const char* const folderName)
        : RenderResource(folderName, RES_PBR_MATERIAL)
    {
        for (unsigned int i = 0; i < PBRTT_MAX; i++)
        {
            arrTexture[i] = nullptr;
        }
    }

    PBRMaterial::~PBRMaterial()
    {
        Free();
    }

    const bool PBRMaterial::Init()
    {
        Renderer* RenderContext = Renderer::GetInstance();
        ResourceManager* ResMgr = RenderContext ? RenderContext->GetResourceManager() : nullptr;

        if (!RenderContext || !ResMgr)
            return false;

        if (RenderResource::Init())
        {
            arrTexture[PBRTT_ALBEDO]     = new Texture(("models/pbr-test/textures/" + szDesc + "/albedo.s3dtex").c_str());
            arrTexture[PBRTT_NORMAL]     = new Texture(("models/pbr-test/textures/" + szDesc + "/normal.s3dtex").c_str());
            arrTexture[PBRTT_ROUGHNESS]  = new Texture(("models/pbr-test/textures/" + szDesc + "/roughness.s3dtex").c_str());
            arrTexture[PBRTT_MATERIAL]   = new Texture(("models/pbr-test/textures/" + szDesc + "/metallic.s3dtex").c_str());

            // Other free threads might pick up the above textures for
            // initialization before we get a chance to do it from here.
            for (unsigned int i = 0; i < PBRTT_MAX; i++)
            {
                arrTexture[i]->Init();
            }

            bIsInitialized = true;
            return true;
        }

        return false;
    }

    void PBRMaterial::Free()
    {
        if (!bIsInitialized)
            return;

        RenderResource::Free();

        for (unsigned int i = 0; i < PBRTT_MAX; i++)
        {
            arrTexture[i]->Free();
            arrTexture[i] = nullptr;
        }
    }
}
