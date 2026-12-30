// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The video capture's pacing and encoder settings: the frames due at each
// point of the sound device's clock, the files a capture writes, and the
// ffmpeg arguments that encode the frames and join them to the mix. Where
// ffmpeg is installed, a short capture is made with it and played back, and
// one it refuses says why.
#include "oa/app/shell/video_capture.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace {

int failures = 0;

void check(bool condition, const char* expression, const char* file, int line) {
    if (!condition) {
        std::fprintf(stderr, "%s:%d: check failed: %s\n", file, line, expression);
        ++failures;
    }
}

#define CHECK(condition) check((condition), #condition, __FILE__, __LINE__)

using namespace oa::app;

// Sample frames of one video frame: 48000 / 30.
constexpr uint64_t samples_per_frame = 1600;

// The value that follows `option` in `arguments`, or "" when it has none.
std::string after(const std::vector<std::string>& arguments, const std::string& option) {
    const auto found = std::find(arguments.begin(), arguments.end(), option);
    return found == arguments.end() || found + 1 == arguments.end() ? std::string() : *(found + 1);
}

void test_frames_due() {
    // Frame 0 shows the screen from the start; frame n from n / 30 seconds.
    CHECK(capture_frames_due(0) == 1);
    CHECK(capture_frames_due(samples_per_frame - 1) == 1);
    CHECK(capture_frames_due(samples_per_frame) == 2);
    CHECK(capture_frames_due(capture_sample_rate) == capture_frame_rate + 1);
    // An hour of sound is 108000 frames on, without drift.
    const uint64_t hour = uint64_t{capture_sample_rate} * 3600;
    CHECK(capture_frames_due(hour) == capture_frame_rate * 3600 + 1);
}

void test_files() {
    const auto files = capture_files(std::filesystem::path("videos") / "showcase.mp4");
    CHECK(files.video == std::filesystem::path("videos") / "showcase.mp4");
    CHECK(files.frames == std::filesystem::path("videos") / "showcase.capture-frames.mp4");
    CHECK(files.mix == std::filesystem::path("videos") / "showcase.capture-mix.f32");
    CHECK(files.log == std::filesystem::path("videos") / "showcase.capture-log.txt");
}

void test_frame_encoder() {
    const auto files = capture_files("showcase.mp4");
    const auto arguments = frame_encoder_arguments(files, 1280, 1024);
    CHECK(!arguments.empty() && arguments.front() == capture_encoder);
    // Raw RGB frames of the window's size on standard input, 30 a second.
    CHECK(after(arguments, "-f") == "rawvideo");
    CHECK(after(arguments, "-pix_fmt") == "rgb24");
    CHECK(after(arguments, "-video_size") == "1280x1024");
    CHECK(after(arguments, "-framerate") == "30");
    CHECK(after(arguments, "-i") == "-");
    // ffmpeg 9.1 refuses the size of an input's queue, so none is asked for.
    CHECK(std::ranges::find(arguments, "-thread_queue_size") == arguments.end());
    // H.264 High profile, 4:2:0 in BT.709, constant quality 18, two B-frames
    // and closed groups of 15 frames.
    CHECK(after(arguments, "-c:v") == "libx264");
    CHECK(after(arguments, "-profile:v") == "high");
    CHECK(after(arguments, "-crf") == "18");
    CHECK(after(arguments, "-vf").find("format=yuv420p") != std::string::npos);
    CHECK(after(arguments, "-vf").find("out_color_matrix=bt709") != std::string::npos);
    CHECK(after(arguments, "-vf").find("color_primaries=bt709") != std::string::npos);
    CHECK(after(arguments, "-vf").find("color_trc=bt709") != std::string::npos);
    CHECK(after(arguments, "-bf") == "2");
    CHECK(after(arguments, "-g") == "15");
    CHECK(after(arguments, "-flags") == "+cgop");
    CHECK(arguments.back() == "showcase.capture-frames.mp4");
}

void test_join() {
    const auto files = capture_files("showcase.mp4");
    const auto arguments = join_arguments(files, 90);
    CHECK(!arguments.empty() && arguments.front() == capture_encoder);
    // The frames as encoded, and the mix as SDL's disk driver writes it.
    CHECK(after(arguments, "-i") == "showcase.capture-frames.mp4");
    CHECK(after(arguments, "-f") == "f32le");
    CHECK(after(arguments, "-ac") == "2");
    CHECK(
        std::find(arguments.begin(), arguments.end(), "showcase.capture-mix.f32") != arguments.end()
    );
    CHECK(after(arguments, "-c:v") == "copy");
    // AAC at 48 kHz and 384 kbit/s, cut to the 90 frames' three seconds.
    CHECK(after(arguments, "-c:a") == "aac");
    CHECK(after(arguments, "-aac_coder") == "fast");
    CHECK(after(arguments, "-b:a") == "384k");
    CHECK(after(arguments, "-ar") == "48000");
    CHECK(after(arguments, "-t") == "3.000000");
    CHECK(after(arguments, "-movflags") == "+faststart");
    CHECK(arguments.back() == "showcase.mp4");
}

// The frame the captures below are made of, and the most a colour may move
// on its way through the encoder.
constexpr int frame_width = 64;
constexpr int frame_height = 48;
constexpr std::size_t frame_bytes = std::size_t{frame_width} * frame_height * 3;
constexpr int colour_slack = 12;
// How long each of the two pictures shows, in milliseconds.
constexpr uint64_t picture_ms = 400;

// Runs the encoder with `arguments` and returns its exit status; -1 when it
// cannot be started.
int run_encoder(const std::vector<std::string>& arguments) {
    std::vector<const char*> argv{capture_encoder};
    for (const auto& argument : arguments)
        argv.push_back(argument.c_str());
    argv.push_back(nullptr);
    SDL_Process* process = SDL_CreateProcess(argv.data(), false);
    if (process == nullptr)
        return -1;
    int status = -1;
    const bool exited = SDL_WaitProcess(process, true, &status);
    SDL_DestroyProcess(process);
    return exited ? status : -1;
}

std::vector<uint8_t> bytes_of(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

// Whether the pixel in the middle of the frame at `frame` is `red`, `green`
// and `blue`, as near as the encoder keeps it.
bool shows(const uint8_t* frame, int red, int green, int blue) {
    const uint8_t* pixel =
        frame + (std::size_t{frame_height / 2} * frame_width + frame_width / 2) * 3;
    return std::abs(pixel[0] - red) <= colour_slack && std::abs(pixel[1] - green) <= colour_slack &&
           std::abs(pixel[2] - blue) <= colour_slack;
}

// Captures a red picture, then a blue one, from a renderer with no window.
void capture_pictures(const std::filesystem::path& video) {
    prepare_capture_audio(video);
    SDL_Surface* target = SDL_CreateSurface(frame_width, frame_height, SDL_PIXELFORMAT_XRGB8888);
    SDL_Renderer* renderer = SDL_CreateSoftwareRenderer(target);
    CHECK(renderer != nullptr);

    struct Close {
        SDL_Surface* target;
        SDL_Renderer* renderer;

        ~Close() {
            SDL_DestroyRenderer(renderer);
            SDL_DestroySurface(target);
        }
    } close{target, renderer};

    VideoCapture capture(video, frame_width, frame_height);
    const uint64_t began = SDL_GetTicks();
    for (uint64_t now = began; now < began + 2 * picture_ms; now = SDL_GetTicks()) {
        const bool first = now < began + picture_ms;
        SDL_SetRenderDrawColor(renderer, first ? 200 : 20, 30, first ? 20 : 200, 255);
        SDL_RenderClear(renderer);
        capture.add_frame(renderer);
        SDL_Delay(5);
    }
    capture.finish();
}

// The driver SDL would play the next game's sound through, "" for its own choice.
std::string sound_driver() {
    const char* name = SDL_GetHint(SDL_HINT_AUDIO_DRIVER);
    return name != nullptr ? name : "";
}

void test_real_capture(const std::filesystem::path& folder) {
    const auto files = capture_files(folder / "pictures.mp4");
    const std::string driver = sound_driver();
    try {
        capture_pictures(files.video);
    } catch (const CaptureError& error) {
        std::fprintf(stderr, "%s\n", error.what());
        CHECK(!"the capture is made");
        return;
    }
    CHECK(std::filesystem::exists(files.video));
    CHECK(!std::filesystem::exists(files.frames));
    CHECK(!std::filesystem::exists(files.mix));
    CHECK(!std::filesystem::exists(files.log));
    // The next game of the process has the sound back.
    CHECK(sound_driver() == driver);

    const auto pictures = folder / "pictures.rgb";
    const auto mix = folder / "pictures.f32";
    CHECK(
        run_encoder(
            {"-loglevel",
             "error",
             "-y",
             "-i",
             files.video.string(),
             "-map",
             "0:v:0",
             "-pix_fmt",
             "rgb24",
             "-f",
             "rawvideo",
             pictures.string(),
             "-map",
             "0:a:0",
             "-f",
             "f32le",
             mix.string()}
        ) == 0
    );
    const auto frames = bytes_of(pictures);
    const std::size_t count = frames.size() / frame_bytes;
    CHECK(frames.size() % frame_bytes == 0);
    // Two thirds of a second at the least, though the machine is busy.
    CHECK(count >= 20);
    if (count == 0)
        return;
    CHECK(shows(frames.data(), 200, 30, 20));
    CHECK(shows(frames.data() + (count - 1) * frame_bytes, 20, 30, 200));
    // As much sound as picture, but for the encoder's last block of 1024.
    const auto sound = static_cast<double>(bytes_of(mix).size()) /
                       (sizeof(float) * capture_channels * capture_sample_rate);
    const auto shown = static_cast<double>(count) / static_cast<double>(capture_frame_rate);
    CHECK(std::abs(sound - shown) < 0.05);
}

// The encoder cannot write its frames, because a folder has their name.
void test_encoder_stops(const std::filesystem::path& folder) {
    const auto files = capture_files(folder / "refused.mp4");
    const std::string driver = sound_driver();
    std::filesystem::create_directories(files.frames);
    std::string message;
    try {
        capture_pictures(files.video);
    } catch (const CaptureError& error) {
        message = error.what();
    }
    std::fprintf(stderr, "refused: %s\n", message.c_str());
    CHECK(message.starts_with(
        "video capture: the video is not made: ffmpeg stopped while it was "
        "encoding the frames (exit status "
    ));
    // What ffmpeg itself said names the file.
    CHECK(message.find(" and said:\n") != std::string::npos);
    CHECK(message.find("refused.capture-frames.mp4") != std::string::npos);
    CHECK(!std::filesystem::exists(files.video));
    CHECK(sound_driver() == driver);
}

} // namespace

// With "--encoder" the installed ffmpeg makes the captures; otherwise the
// checks need no other program.
int main(int argc, char** argv) {
    constexpr int skipped = 77;
    if (argc > 1 && std::string(argv[1]) == "--encoder") {
        if (run_encoder({"-version"}) != 0) {
            std::puts("ffmpeg is not installed: no capture is made");
            return skipped;
        }
        const std::filesystem::path folder = "video-capture-test-files";
        std::filesystem::remove_all(folder);
        std::filesystem::create_directories(folder);
        test_real_capture(folder);
        test_encoder_stops(folder);
        std::filesystem::remove_all(folder);
        SDL_Quit();
        return failures == 0 ? 0 : 1;
    }
    test_frames_due();
    test_files();
    test_frame_encoder();
    test_join();
    if (failures != 0)
        std::fprintf(stderr, "%d video capture checks failed\n", failures);
    return failures == 0 ? 0 : 1;
}
