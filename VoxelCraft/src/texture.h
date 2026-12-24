#pragma once
#include "common.h"

namespace vc {

class TextureAtlas {
public:
    bool build();
    void bind() const;
    void unbind() const;
    unsigned int id() const { return m_texId; }
    int tileSize() const { return m_tileSize; }
    int tilesPerRow() const { return m_tilesPerRow; }

    // Returns UV rect (u0,v0,u1,v1) for a tile index
    void uvRect(int tileIndex, float& u0, float& v0, float& u1, float& v1) const;

private:
    unsigned int m_texId = 0;
    int m_tileSize = 16;
    int m_tilesPerRow = 8; // 8x8 atlas = 64 tiles
    int m_atlasSize = 128;
};

struct BlockFaceTiles {
    int top;
    int bottom;
    int side;
};

BlockFaceTiles tilesForBlock(BlockId id);

} // namespace vc
