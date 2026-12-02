#include "knownFiles.h"

namespace {
const KnownFile kKnownFiles[] = {
#include "knownFiles.inc"
};
}  // namespace

const KnownFile* knownFiles(size_t& count)
{
    count = sizeof(kKnownFiles) / sizeof(kKnownFiles[0]);
    return kKnownFiles;
}
