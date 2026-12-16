/*
 *  Copyright (C) 2005-2018 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "SlideShowPictureGL.h"

#include "ServiceBroker.h"
#include "guilib/Texture.h"
#include "rendering/gl/RenderSystemGL.h"
#include "utils/GLUtils.h"
#include "windowing/WinSystem.h"

std::unique_ptr<CSlideShowPic> CSlideShowPic::CreateSlideShowPicture()
{
  return std::make_unique<CSlideShowPicGL>();
}

void CSlideShowPicGL::Render(float* x, float* y, CTexture* pTexture, UTILS::COLOR::Color color)
{
  // The slideshow has already rotated, panned and scaled these corners.
  // Sample only the image area of the Xbox power-of-two texture.
  float u = 0, v = 0;
  if (pTexture)
  {
    pTexture->LoadToGPU();
    pTexture->BindToUnit(0);
    glEnable(GL_TEXTURE_2D);
    glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    u = static_cast<float>(pTexture->GetWidth()) / pTexture->GetTextureWidth();
    v = static_cast<float>(pTexture->GetHeight()) / pTexture->GetTextureHeight();
  }
  else
    glDisable(GL_TEXTURE_2D);

  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  glEnable(GL_BLEND);
  glBegin(GL_QUADS);
  glColor4ub((color >> 16) & 255, (color >> 8) & 255, color & 255, color >> 24);
  for (unsigned i = 0; i < 4; ++i)
  {
    glTexCoord2f(i == 1 || i == 2 ? u : 0, i >= 2 ? v : 0);
    glVertex3f(x[i], y[i], 0);
  }
  glEnd();
  glDisable(GL_TEXTURE_2D);
}
