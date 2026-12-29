#pragma once

namespace rove {
namespace defaults {
inline constexpr int windowWidth=1130, windowHeight=740, sidebarWidth=195;
inline constexpr int storageWidth=580, storageHeight=510;
inline constexpr int dateWidth=165, sizeWidth=100, gridColumns=10;
inline constexpr int gridIconSize=62, listIconSize=29, compactIconSize=18;
inline constexpr int tileWidth=112, tileHeight=101;
inline constexpr int gridLabelChars=13, listLabelChars=80, titleChars=22, noticeChars=70, footChars=80;
inline constexpr int brandIconSize=32, emptyIconSize=42, searchWidth=194, dialogFieldWidth=330;
inline constexpr int noticeMs=5000, refreshMs=400, preferencesMs=250, storageMs=180, searchMs=110;
inline constexpr int asyncReleaseRows=2000;
inline constexpr char dateFormat[]="%Y.%m.%d   %H:%M";
}
} // namespace rove
