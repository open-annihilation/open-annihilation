// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The picture a windowless director render records for each frame. The name
// is read from the renderer seam after the frame is drawn, so a picture the
// machine drew in place of the one that was asked for is the one named, and
// a switch back to the classic picture is named as that.

#include "oa/app/director_output.hpp"

#include "oa/app/shell/renderer_picture.hpp"

namespace oa::app {

void note_director_picture(RunDescription& run, uint64_t frame) {
    const std::string name(engine_picture_name());
    if (!run.pictures.empty() && run.pictures.back().name == name &&
        run.pictures.back().last_frame + 1 == frame) {
        run.pictures.back().last_frame = frame;
        return;
    }
    run.pictures.push_back(DrawnPicture{frame, frame, name});
}

} // namespace oa::app
