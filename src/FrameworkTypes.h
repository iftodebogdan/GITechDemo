/*=============================================================================
 * This file is part of the "GITechDemo" application
 * Copyright (C) Iftode Bogdan-Marius <iftode.bogdan@gmail.com>
 *
 *      File:   FrameworkTypes.h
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

#ifndef FRAMEWORK_TYPES_H_
#define FRAMEWORK_TYPES_H_

// Brings the framework's render pass and render resource classes into the application's namespace

#include <SynesthesiaCore/render/RenderPass.h>
#include <SynesthesiaCore/render/RenderResource.h>
#include <SynesthesiaCore/render/ArtistParameter.h>
#include <SynesthesiaCore/app/Time.h>

namespace GITechDemoApp
{
    using SynesthesiaCore::RenderPass;
    using SynesthesiaCore::RenderResource;
    using SynesthesiaCore::Model;
    using SynesthesiaCore::Texture;
    using SynesthesiaCore::Shader;
    using SynesthesiaCore::RenderTarget;
    using SynesthesiaCore::ShaderConstantTemplate;
    using SynesthesiaCore::ArtistParameter;
    using SynesthesiaCore::Time;
}

#endif // FRAMEWORK_TYPES_H_
