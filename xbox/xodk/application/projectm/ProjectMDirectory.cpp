// SPDX-License-Identifier: GPL-2.0-or-later
#include <windows.h>
#include <dirent.h>
#include <string>
#include <cstring>
#include <algorithm>
#include <new>
#include <GL/gl.h>
struct ProjectMDirectory
{
  HANDLE handle;
  WIN32_FIND_DATAA data;
  bool first{true};
  dirent entry{};
};
extern "C" DIR* opendir(const char* path)
{
  std::string pattern(path);
  std::replace(pattern.begin(), pattern.end(), '/', '\\');
  if (pattern.empty() || pattern.back() != '\\') pattern += '\\';
  pattern += '*';
  auto* dir = new (std::nothrow) ProjectMDirectory;
  if (!dir) return nullptr;
  dir->handle = FindFirstFileA(pattern.c_str(), &dir->data);
  if (dir->handle == INVALID_HANDLE_VALUE)
  {
    delete dir;
    return nullptr;
  }
  return reinterpret_cast<DIR*>(dir);
}
extern "C" dirent* readdir(DIR* pointer)
{
  auto* dir = reinterpret_cast<ProjectMDirectory*>(pointer);
  if (!dir->first && !FindNextFileA(dir->handle, &dir->data)) return nullptr;
  dir->first = false;
  std::strncpy(dir->entry.d_name, dir->data.cFileName, sizeof(dir->entry.d_name)-1);
  return &dir->entry;
}
extern "C" int closedir(DIR* pointer)
{
  auto* dir = reinterpret_cast<ProjectMDirectory*>(pointer);
  const bool closed = FindClose(dir->handle);
  delete dir;
  return closed ? 0 : -1;
}
extern "C" void APIENTRY glGenerateMipmap(GLenum target);
extern "C" void APIENTRY glGenerateMipmapOES(GLenum target) { glGenerateMipmap(target); }
