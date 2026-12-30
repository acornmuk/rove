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
inline constexpr int propertiesWidth=440, propertiesHeight=520, propertiesIconSize=48;
inline constexpr int propertiesKeyChars=14, propertiesValueChars=42;
inline constexpr int propertiesCardGap=12, propertiesRowGap=7, propertiesColumnGap=12;
inline constexpr int textInspectLimit=4*1024*1024, textChunkBytes=64*1024, propertiesProgressMs=120;
inline constexpr int videoProbeBytes=1024*1024, videoAnalyzeUsec=2*1000*1000;
inline constexpr int asyncReleaseRows=2000;
inline constexpr char dateFormat[]="%Y.%m.%d   %H:%M";
}
} // namespace rove
