// Copyright 2019 Google LLC & Bastiaan Konings
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

// written by bastiaan konings schuiling 2008 - 2014
// this work is public domain. the code is undocumented, scruffy, untested, and should generally not be used for anything important.
// i do not offer support, so don't ask. to be used for inspiration :)

#include "image.hpp"

#include "../windowmanager.hpp"

#include "SDL2/SDL2_rotozoom.h"

#include <algorithm>

namespace blunted {

Gui2Image::Gui2Image(Gui2WindowManager *windowManager, const std::string &name,
                     float x_percent, float y_percent, float width_percent,
                     float height_percent)
    : Gui2View(windowManager, name, x_percent, y_percent, width_percent,
               height_percent) {
    int x, y, w, h;
    windowManager->GetCoordinates(x_percent, y_percent, width_percent, height_percent, x, y, w, h);
    image = windowManager->CreateImage2D(name, w, h, true);
  }

  Gui2Image::~Gui2Image() {
  }

  void Gui2Image::LoadImageCropped(const std::string &filename, float cropW, float cropH, const std::string &mask) {
    SDL_Surface *imageSurfTmp = IMG_Load(filename.c_str());
    if (imageSurfTmp && (cropW < 1.0f || cropH < 1.0f)) {
      SDL_Rect r = { 0, 0, std::max(1, int(imageSurfTmp->w * cropW)), std::max(1, int(imageSurfTmp->h * cropH)) };
      SDL_Surface *src = SDL_ConvertSurfaceFormat(imageSurfTmp, SDL_PIXELFORMAT_RGBA32, 0);
      SDL_Surface *part = SDL_CreateRGBSurfaceWithFormat(0, r.w, r.h, 32, SDL_PIXELFORMAT_RGBA32);
      SDL_SetSurfaceBlendMode(src, SDL_BLENDMODE_NONE); // copia tal cual, con su alfa
      SDL_BlitSurface(src, &r, part, 0);
      SDL_FreeSurface(src);
      SDL_FreeSurface(imageSurfTmp);
      imageSurfTmp = part;
    }
    SDL_Surface *maskTmp = imageSurfTmp && !mask.empty() ? IMG_Load(mask.c_str()) : 0;
    if (maskTmp) {
      SDL_Surface *m = SDL_ConvertSurfaceFormat(maskTmp, SDL_PIXELFORMAT_RGBA32, 0);
      SDL_FreeSurface(maskTmp);
      if (imageSurfTmp->format->format != SDL_PIXELFORMAT_RGBA32) {
        SDL_Surface *rgba = SDL_ConvertSurfaceFormat(imageSurfTmp, SDL_PIXELFORMAT_RGBA32, 0);
        SDL_FreeSurface(imageSurfTmp);
        imageSurfTmp = rgba;
      }
      SDL_LockSurface(imageSurfTmp);
      SDL_LockSurface(m);
      for (int y = 0; y < imageSurfTmp->h; y++) {
        Uint8 *row = (Uint8*)imageSurfTmp->pixels + y * imageSurfTmp->pitch;
        const Uint8 *mrow = (const Uint8*)m->pixels + (y * m->h / imageSurfTmp->h) * m->pitch;
        for (int x = 0; x < imageSurfTmp->w; x++) row[x * 4 + 3] = row[x * 4 + 3] * mrow[(x * m->w / imageSurfTmp->w) * 4 + 3] / 255;
      }
      SDL_UnlockSurface(m);
      SDL_UnlockSurface(imageSurfTmp);
      SDL_FreeSurface(m);
    }
    imageSource = windowManager->CreateImage2D(name + "source", imageSurfTmp->w, imageSurfTmp->h, false);

    boost::intrusive_ptr < Resource<Surface> > surfaceRes = imageSource->GetImage();
    surfaceRes->resourceMutex.lock();
    surfaceRes->GetResource()->SetData(imageSurfTmp);
    surfaceRes->resourceMutex.unlock();

    Redraw();
  }

  void Gui2Image::LoadLogo(const std::string &filename, float scale) {
    SDL_Surface *s = IMG_Load(filename.c_str());
    if (!s) return;
    int x, y, w, h;
    windowManager->GetCoordinates(x_percent, y_percent, width_percent, height_percent, x, y, w, h);
    float z = std::min((float)w / s->w, (float)h / s->h) * scale;
    float nw = width_percent * s->w * z / w, nh = height_percent * s->h * z / h;
    SDL_FreeSurface(s);
    SetPosition(x_percent + (width_percent - nw) * 0.5f, y_percent + (height_percent - nh) * 0.5f);
    SetSize(nw, nh);
    LoadImage(filename);
  }

  void Gui2Image::Redraw() {

    // paste source image onto screen image
    if (imageSource != boost::intrusive_ptr<Image2D>()) {

      // get image
      boost::intrusive_ptr < Resource<Surface> > surfaceRes = imageSource->GetImage();
      surfaceRes->resourceMutex.lock();

      SDL_Surface *imageSurfTmp = surfaceRes->GetResource()->GetData();

      int x, y, w, h;
      windowManager->GetCoordinates(x_percent, y_percent, width_percent, height_percent, x, y, w, h);

      double zoomx;
      zoomx = (double)w / imageSurfTmp->w;
      double zoomy;
      zoomy = (double)h / imageSurfTmp->h;
      SDL_Surface *imageSurf = zoomSurface(imageSurfTmp, zoomx, zoomy, 1);
      //printf("actually resized to %i %i\n", imageSurf->w, imageSurf->h);

      surfaceRes->resourceMutex.unlock();

      surfaceRes = image->GetImage();
      surfaceRes->resourceMutex.lock();

      surfaceRes->GetResource()->SetData(imageSurf);

      surfaceRes->resourceMutex.unlock();

      image->OnChange();
    }

  }

  void Gui2Image::GetImages(std::vector < boost::intrusive_ptr<Image2D> > &target) {
    target.push_back(image);
    Gui2View::GetImages(target);
  }

  void Gui2Image::SetSize(float new_width_percent, float new_height_percent) {
    Gui2View::SetSize(new_width_percent, new_height_percent);

    int x, y, w, h;
    windowManager->GetCoordinates(x_percent, y_percent, width_percent, height_percent, x, y, w, h);
    //printf("resized to %i %i\n", w, h);

    image->Resize(w, h);
    Redraw();
  }

  void Gui2Image::SetZoom(float zoomx, float zoomy) {

    // paste source image onto screen image
    if (imageSource != boost::intrusive_ptr<Image2D>()) {

      // get image
      boost::intrusive_ptr < Resource<Surface> > surfaceRes = imageSource->GetImage();
      surfaceRes->resourceMutex.lock();

      SDL_Surface *imageSurfTmp = surfaceRes->GetResource()->GetData();

      int x, y, w, h;
      windowManager->GetCoordinates(x_percent, y_percent, width_percent, height_percent, x, y, w, h);

      double zoomx1;
      zoomx1 = (double)w / imageSurfTmp->w * zoomx;
      double zoomy1;
      zoomy1 = (double)h / imageSurfTmp->h * zoomy;
      SDL_Surface *imageSurf = zoomSurface(imageSurfTmp, zoomx1, zoomy1, 1);
      //printf("actually resized to %i %i\n", imageSurf->w, imageSurf->h);

      surfaceRes->resourceMutex.unlock();

      image->DrawRectangle(0, 0, w, h, Vector3(0, 0, 0), 0);

      surfaceRes = image->GetImage();
      surfaceRes->resourceMutex.lock();

      SDL_Surface *surface = surfaceRes->GetResource()->GetData();
      SDL_Rect rect;
      rect.x = w * 0.5 - imageSurf->w * 0.5;
      rect.y = h * 0.5 - imageSurf->h * 0.5;
      SDL_BlitSurface(imageSurf, NULL, surface, &rect);

      surfaceRes->resourceMutex.unlock();

      SDL_FreeSurface(imageSurf);

      image->OnChange();
    }
  }

}
