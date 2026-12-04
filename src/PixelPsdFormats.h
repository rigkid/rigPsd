#pragma once

/**
 * @file
 * @brief Register PSD import/export on PixelFormatRegistry for a live MEcs.
 */

namespace rigkit {

class MEcs;

namespace psd {

/** @brief Register .psd codecs on pixel::formatRegistry(@p ecs). */
void registerPixelFormats(MEcs& ecs);

} // namespace psd
} // namespace rigkit
