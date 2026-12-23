// The rules of playing, without a thread of its own: the game side asks for pictures, and the work side calls Step()
// to read ahead and to feed the sound. Movie gives the work side a thread; the tests call both by turns.
#ifndef SEPTIM_MOVIE_PLAYBACK_H
#define SEPTIM_MOVIE_PLAYBACK_H

#include "SampleQueue.h"
#include "septim/movie/Movie.h"
#include "septim/movie/Source.h"

#include <array>
#include <deque>
#include <mutex>

namespace septim::movie
{
class Playback
{
public:
    static std::unique_ptr<Playback> Open(std::unique_ptr<Source> source, const Options& options, std::string& error);
    ~Playback(); // the work side has ended

    // The game side; Movie.h says what these do.
    const Facts& GetFacts() const { return facts_; }
    bool PictureDue();
    Picture TakePicture();
    void Pause();
    void Resume();
    bool Finished();
    Numbers GetNumbers();
    std::string Problem();

    // The work side.
    enum class Work
    {
        Again, // there is more to do now
        Soon,  // the sound output wants to be fed again in a few milliseconds
        Wait,  // nothing to do until the game takes a picture or resumes
    };
    Work Step();
    void Fail(const char* why); // the work side cannot go on

private:
    struct Slot
    {
        std::uint8_t* pixels = nullptr;
        Time time{};
        std::int64_t index = 0;
        bool mustShow = false; // however late it is
        bool used = false;
    };
    enum class PicturePhase
    {
        Reading,
        PassEnded, // a loop, until the sound says when the next pass starts
        Done,
    };
    enum class SoundPhase
    {
        Reading,
        Skipping, // the rest of a sound track that is longer than the pictures
        Ended,
    };

    Playback(std::unique_ptr<Source> source, const Options& options);
    bool Prepare(const Options& options, std::string& error);

    Time FramesToTime(std::int64_t frames) const;
    std::int64_t TimeToFrames(Time time) const;

    // With mutex_ held.
    Time MovieTime();
    void ReadPlayed();
    void SkipSound();
    std::int64_t EndFrame() const;
    bool CheckEnd();
    void StartSound();
    void StopSound();
    void DropFront();
    void DropLate(Time now);
    Slot* FreeSlot();
    void Enqueue(Slot& slot, Time time, bool mustShow);
    void Note(const std::string& problem);
    void WriteSound();

    // The work side, without mutex_.
    bool ReadPicture();
    void PictureRead(Slot& slot, Time time);
    void PicturesEnd(Slot& slot, bool broken);
    bool ReadSound();
    bool FinishSoundPass();
    void PadTo(std::int64_t frame, std::size_t room);
    void TrimTo(std::int64_t frame);
    void NextSoundPass(SoundPhase phase);

    const std::unique_ptr<Source> source_;
    const Facts facts_;
    const Clock& clock_;
    const bool loop_;
    SoundOutput* sound_ = nullptr; // fixed after Prepare
    Time period_{};                // how long a picture stays

    std::mutex mutex_;

    // Under mutex_.
    std::vector<std::uint8_t> memory_;
    int rowBytes_ = 0;
    std::array<Slot, 4> slots_;
    std::array<Slot*, 4> queue_{}; // pictures ahead, the oldest first
    int queued_ = 0;
    Slot* current_ = nullptr;
    bool started_ = false;
    bool paused_ = false;
    bool finished_ = false;
    bool soundRunning_ = false;
    Time timerBase_{}; // movie time 0 on the clock, without sound
    Time held_{};      // the movie time while paused

    // The sound as a clock. `played_` and `taken_` count the frames of the output; a place in the movie's sound is that
    // number and `skipped_`, the frames that were never offered because their time had passed.
    std::int64_t played_ = 0;
    std::int64_t taken_ = 0;
    std::int64_t skipped_ = 0;
    struct Skip
    {
        std::int64_t at; // counts once this many are played
        std::int64_t frames;
    };
    std::deque<Skip> skips_;
    Time movedAt_{};       // on the clock: when the output last played something, or had nothing to play
    bool refused_ = false; // the output has nothing left to play, and still does not take what it is offered
    Time idle_{};          // while paused: how long that was ago
    bool stuck_ = false;   // the output stands still, and the timer goes on from stuckFrom_
    Time stuckFrom_{};
    Time reached_{}; // the movie time never goes back

    bool picturesEnded_ = false;
    bool broken_ = false;
    Time pictureEnd_{}; // the end of the last picture, once picturesEnded_
    bool soundEnded_ = false;
    std::int64_t soundEnd_ = 0;
    Time lateSince_{-1}; // on the clock: since when every picture read was too late
    Time lastRead_{};    // on the clock: when the last picture was read
    bool newestDropped_ = false;
    Numbers numbers_;
    std::string problem_;

    // Only for the work side.
    PicturePhase picturePhase_ = PicturePhase::Reading;
    Time passStart_{};      // of the pictures' pass through the file
    Time newestTime_{};     // of the picture read last
    bool passHasPicture_ = false;
    std::int64_t passPictureFrames_ = -1; // length of the pictures' pass in sound frames, once known
    SampleQueue samples_;
    SoundPhase soundPhase_ = SoundPhase::Reading;
    std::int64_t soundRead_ = 0;      // frames put into samples_ since the start, silence too
    std::int64_t soundPassStart_ = 0; // of the sound's pass
    std::int64_t soundPassLength_ = 0;
    std::int64_t nextPassStart_ = -1; // set when the sound is one pass ahead of the pictures
    std::int64_t expectedFrames_ = 0; // length of a pass as the file says it, 0 if it does not
};
} // namespace septim::movie

#endif
