#ifndef SOLO_COLLECTIONS_EXTRA_CATALOG_H
#define SOLO_COLLECTIONS_EXTRA_CATALOG_H

#include "SoloCollectionsMountCatalog.h"
#include "SoloCollectionsSetCatalog.h"
#include "Categories/Appearance/SoloCollectionsAppearanceCatalog.h"

#include <cstddef>
#include <string>
#include <vector>

namespace SoloCollections
{
struct ExtraCatalogLoadStats
{
    std::string Directory;
    std::size_t Mounts = 0;
    std::size_t Appearances = 0;
    std::size_t Sets = 0;
};

std::size_t AppendExtraMountCollections(std::vector<MountCollectionDefinition>& out);
std::size_t AppendExtraAppearanceCollections(std::vector<AppearanceCollectionDefinition>& out);
std::size_t AppendExtraSetCollections(std::vector<SetCollectionDefinition>& out);
ExtraCatalogLoadStats const& GetExtraCatalogLoadStats();
}

#endif
