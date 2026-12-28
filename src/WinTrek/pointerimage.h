#ifndef _POINTERIMAGE_H_
#define _POINTERIMAGE_H_

#include <functional>
#include <string>

// The mouse pointer with this name: the new one (src/Inc/pointershapes.h) while fnModern says so, and otherwise the old picture from cursor.mdl.
// It follows the size of the window and the colors of the new screens.
TRef<Image> CreatePointerImage(const std::string& strName, Image* pimageOld, const std::function<bool()>& fnModern);

#endif
