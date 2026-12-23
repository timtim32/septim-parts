#include "Playback.h"

#include <cstdlib>

namespace septim::movie
{
namespace
{
using namespace std::chrono_literals;

constexpr int kMaxSide = 8192;
constexpr int kMaxSoundRate = 192000;
constexpr std::uintptr_t kAlign = 64;

// A picture that comes later than this is not worth showing when a newer one is on its way.
constexpr Time kTooLate = 100ms;
// With nothing but late pictures, one is shown all the same before this much time has passed: two a second.
constexpr Time kPatience = 500ms;
// A sound output that plays nothing for this long does not hold the movie up any more.
constexpr Time kStuck = 1s;
// Sound and pictures of a loop may differ this much before the pictures decide.
constexpr int kSeamPerSecond = 20; // 1/20 s

class SteadyClock : public Clock
{
public:
    Time Now() const override { return std::chrono::steady_clock::now().time_since_epoch(); }
};
const SteadyClock kSteadyClock;

bool GoodFacts(const Facts& f)
{
    return f.width > 0 && f.height > 0 && f.width <= kMaxSide && f.height <= kMaxSide && f.rateNum > 0 &&
           f.rateDen > 0 && f.rateNum / f.rateDen <= 1000 && f.rateDen / f.rateNum <= 10 && f.frames >= 0;
}
} // namespace

std::unique_ptr<Playback> Playback::Open(std::unique_ptr<Source> source, const Options& options, std::string& error)
{
    std::unique_ptr<Playback> p(new Playback(std::move(source), options));
    if (!p->Prepare(options, error))
        return nullptr;
    return p;
}

Playback::Playback(std::unique_ptr<Source> source, const Options& options)
    : source_(std::move(source)), facts_(source_->GetFacts()), clock_(options.clock ? *options.clock : kSteadyClock),
      loop_(options.loop)
{
}

Playback::~Playback() { StopSound(); }

bool Playback::Prepare(const Options& options, std::string& error)
{
    if (!GoodFacts(facts_))
    {
        error = "impossible size or frame rate";
        return false;
    }
    period_ = Time(std::int64_t{1'000'000'000} * facts_.rateDen / facts_.rateNum);

    const bool goodSound = facts_.sound && facts_.soundRate > 0 && facts_.soundRate <= kMaxSoundRate &&
                           (facts_.soundChannels == 1 || facts_.soundChannels == 2);
    if (goodSound && options.sound)
    {
        if (options.sound->Open(facts_.soundRate, facts_.soundChannels))
            sound_ = options.sound;
        else
            Note("no sound output, plays silent");
    }
    if (sound_)
    {
        // Half a second, which leaves as much again for what the source has decoded and not yet given.
        samples_.Allocate(static_cast<std::size_t>(facts_.soundRate / 2 + 1), facts_.soundChannels);
        expectedFrames_ = TimeToFrames(Time(static_cast<std::int64_t>(
            static_cast<double>(facts_.frames) * 1e9 * facts_.rateDen / facts_.rateNum)));
    }
    else
        source_->IgnoreSound();

    // Each picture starts at a multiple of 64 and ends with 64 bytes to spare, for a fast copy.
    rowBytes_ = (facts_.width * 4 + 63) / 64 * 64;
    const std::size_t pictureBytes = static_cast<std::size_t>(rowBytes_) * static_cast<std::size_t>(facts_.height) + 64;
    memory_.resize(pictureBytes * slots_.size() + kAlign);
    std::uint8_t* pixels = memory_.data() + (kAlign - reinterpret_cast<std::uintptr_t>(memory_.data()) % kAlign);
    for (Slot& s : slots_)
    {
        s.pixels = pixels;
        pixels += pictureBytes;
    }

    Time time{};
    Read r = Read::Again;
    while (r == Read::Again)
        r = source_->ReadPicture(time);
    if (r != Read::Got)
    {
        error = "no picture in it";
        const std::string why = source_->Problem();
        if (!why.empty())
            error += ": " + why;
        return false;
    }
    PictureRead(slots_[0], time);
    return true;
}

Time Playback::FramesToTime(std::int64_t frames) const
{
    const std::int64_t rate = facts_.soundRate;
    return Time(frames / rate * 1'000'000'000 + frames % rate * 1'000'000'000 / rate);
}

std::int64_t Playback::TimeToFrames(Time time) const // rounded up
{
    const std::int64_t rate = facts_.soundRate;
    const std::int64_t ns = time.count();
    return ns / 1'000'000'000 * rate + (ns % 1'000'000'000 * rate + 999'999'999) / 1'000'000'000;
}

// ---- The game side ----

bool Playback::PictureDue()
{
    std::lock_guard lock(mutex_);
    if (queued_ == 0)
        return false;
    if (!started_)
        return true;
    const Time now = MovieTime();
    DropLate(now);
    return queued_ > 0 && queue_[0]->time <= now;
}

Picture Playback::TakePicture()
{
    std::lock_guard lock(mutex_);
    const Time now = MovieTime();
    if (started_)
        DropLate(now);
    if (queued_ > 0 && (!started_ || queue_[0]->time <= now))
    {
        if (current_)
            current_->used = false;
        current_ = queue_[0];
        --queued_;
        std::move(queue_.begin() + 1, queue_.begin() + 1 + queued_, queue_.begin());
        ++numbers_.shown;
        if (started_)
            numbers_.largestDelay = std::max(numbers_.largestDelay, now - current_->time);
        else
        {
            started_ = true;
            timerBase_ = movedAt_ = clock_.Now();
            if (!paused_)
                StartSound();
        }
    }
    if (!current_)
        return {};
    return {current_->pixels, rowBytes_, facts_.width, facts_.height, current_->time};
}

void Playback::Pause()
{
    std::lock_guard lock(mutex_);
    if (paused_)
        return;
    held_ = MovieTime();
    idle_ = clock_.Now() - movedAt_;
    paused_ = true;
    StopSound();
}

void Playback::Resume()
{
    std::lock_guard lock(mutex_);
    if (!paused_)
        return;
    paused_ = false;
    timerBase_ = clock_.Now() - held_;
    movedAt_ = clock_.Now() - idle_;
    lateSince_ = Time(-1);
    if (started_ && !finished_)
        StartSound();
}

bool Playback::Finished()
{
    std::lock_guard lock(mutex_);
    return CheckEnd();
}

Numbers Playback::GetNumbers()
{
    std::lock_guard lock(mutex_);
    MovieTime();
    if (sound_)
        numbers_.soundSeconds = static_cast<double>(played_) / facts_.soundRate;
    return numbers_;
}

std::string Playback::Problem()
{
    std::lock_guard lock(mutex_);
    return problem_;
}

// ---- With mutex_ held ----

Time Playback::MovieTime()
{
    if (sound_)
        ReadPlayed();
    if (!started_)
        return Time(0);
    if (paused_)
        return held_;
    const Time wall = clock_.Now();
    if (!sound_)
        return wall - timerBase_;

    // After standing still the output first plays what it still had. The movie waits for it, and does not go back.
    reached_ = std::max(reached_, FramesToTime(played_ + skipped_));
    if (wall - movedAt_ >= kStuck)
    {
        if (!stuck_)
        {
            stuck_ = true;
            stuckFrom_ = reached_;
            Note("the sound output stood still, went on by timer");
        }
        reached_ = std::max(reached_, stuckFrom_ + (wall - movedAt_ - kStuck));
    }
    return reached_;
}

void Playback::ReadPlayed()
{
    const std::int64_t played = std::min(sound_->Played(), taken_);
    if (played > played_)
    {
        played_ = played;
        movedAt_ = clock_.Now();
        stuck_ = false;
    }
    else if (played_ == taken_ && !refused_)
        movedAt_ = clock_.Now(); // it ran dry because reading is behind, and that is no fault of the output
    while (!skips_.empty() && skips_.front().at <= played_)
    {
        skipped_ += skips_.front().frames;
        skips_.pop_front();
    }
}

// While the output stands still, the sound of the time that passes is left out. So it is with the picture again as soon
// as the output goes on.
void Playback::SkipSound()
{
    if (!stuck_ || paused_)
        return;
    const std::int64_t size = static_cast<std::int64_t>(samples_.Size());
    const std::int64_t n = std::min(size, TimeToFrames(reached_) - (soundRead_ - size));
    if (n <= 0)
        return;
    samples_.RemoveOldest(static_cast<std::size_t>(n));
    if (skips_.empty() || skips_.back().at != taken_)
        skips_.push_back({taken_, 0});
    skips_.back().frames += n;
}

// Where a movie with sound ends that does not loop, once the pictures ended.
std::int64_t Playback::EndFrame() const
{
    const std::int64_t end = TimeToFrames(pictureEnd_);
    return soundEnded_ && !broken_ ? std::max(end, soundEnd_) : end;
}

bool Playback::CheckEnd()
{
    if (finished_)
        return true;
    if (!started_ || !picturesEnded_ || queued_ > 0)
        return false;
    if (sound_ && !soundEnded_ && !broken_)
        return false;
    if (MovieTime() < (sound_ ? FramesToTime(EndFrame()) : pictureEnd_))
        return false;
    finished_ = true;
    StopSound();
    return true;
}

void Playback::StartSound()
{
    if (sound_ && !soundRunning_)
        sound_->Start();
    soundRunning_ = sound_ != nullptr;
}

void Playback::StopSound()
{
    if (soundRunning_)
        sound_->Stop();
    soundRunning_ = false;
}

void Playback::DropFront()
{
    Slot& s = *queue_[0];
    if (s.index + 1 == numbers_.decoded)
        newestDropped_ = true;
    s.used = false;
    --queued_;
    std::move(queue_.begin() + 1, queue_.begin() + 1 + queued_, queue_.begin());
    ++numbers_.dropped;
}

void Playback::DropLate(Time now)
{
    while (queued_ >= 2 && queue_[1]->time <= now)
        DropFront();
    // Nothing newer is decoded yet, but this one is from before a stall.
    if (queued_ == 1 && !picturesEnded_ && !queue_[0]->mustShow && queue_[0]->time + period_ <= now &&
        queue_[0]->time + kTooLate < now)
        DropFront();
}

Playback::Slot* Playback::FreeSlot()
{
    for (Slot& s : slots_)
        if (!s.used)
            return &s;
    return nullptr;
}

void Playback::Enqueue(Slot& slot, Time time, bool mustShow)
{
    slot.time = time;
    slot.index = numbers_.decoded - 1;
    slot.mustShow = mustShow;
    slot.used = true;
    newestDropped_ = false;
    queue_[static_cast<std::size_t>(queued_++)] = &slot;
}

void Playback::Note(const std::string& problem)
{
    if (problem_.find(problem) != std::string::npos)
        return;
    problem_ += problem_.empty() ? problem : "; " + problem;
}

void Playback::WriteSound()
{
    while (samples_.Size() > 0)
    {
        const SampleQueue::Span s = samples_.Oldest();
        const std::size_t n = std::min(sound_->Take(s.samples, s.frames), s.frames);
        samples_.RemoveOldest(n);
        refused_ = n == 0 && played_ == taken_;
        taken_ += static_cast<std::int64_t>(n);
        if (n < s.frames)
            break;
    }
}

// ---- The work side ----

Playback::Work Playback::Step()
{
    {
        std::lock_guard lock(mutex_);
        if (CheckEnd())
            return Work::Wait;
        if (sound_)
        {
            MovieTime();
            SkipSound();
            WriteSound();
        }
    }
    // The sound first: a late picture is seen less than a hole in the sound is heard.
    const bool soundRead = sound_ && ReadSound();
    const bool pictureRead = ReadPicture();
    if (soundRead || pictureRead)
        return Work::Again;
    std::lock_guard lock(mutex_);
    return started_ && !paused_ && !finished_ ? Work::Soon : Work::Wait;
}

void Playback::Fail(const char* why)
{
    std::lock_guard lock(mutex_);
    Note(why);
    picturesEnded_ = broken_ = finished_ = true;
    StopSound();
}

bool Playback::ReadPicture()
{
    if (picturePhase_ == PicturePhase::Done)
        return false;
    if (picturePhase_ == PicturePhase::PassEnded)
    {
        if (sound_)
        {
            if (nextPassStart_ < 0)
                return false;
            passStart_ = FramesToTime(nextPassStart_);
            nextPassStart_ = -1;
            passPictureFrames_ = -1;
        }
        else
            passStart_ = newestTime_ + period_;
        passHasPicture_ = false;
        picturePhase_ = PicturePhase::Reading;
    }

    Slot* slot;
    {
        std::lock_guard lock(mutex_);
        slot = FreeSlot();
        if (!slot && started_)
        {
            // The game is not asking. Keep up with the clock, so the right picture is there when it does.
            DropLate(MovieTime());
            slot = FreeSlot();
        }
        if (!slot)
            return false;
    }

    // Only this side takes a slot into use, so it stays free while the source decodes.
    Time time{};
    switch (source_->ReadPicture(time))
    {
    case Read::Got:
        PictureRead(*slot, passStart_ + time);
        break;
    case Read::Again:
        break;
    case Read::End:
        PicturesEnd(*slot, false);
        break;
    case Read::Broken:
        PicturesEnd(*slot, true);
        break;
    }
    return true;
}

void Playback::PictureRead(Slot& slot, Time time)
{
    newestTime_ = time;
    passHasPicture_ = true;
    bool mustShow = false;
    {
        std::lock_guard lock(mutex_);
        ++numbers_.decoded;
        const Time now = MovieTime();
        const Time wall = clock_.Now();
        const Time took = wall - lastRead_;
        lastRead_ = wall;
        const bool late = started_ && time + period_ <= now;
        if (!late || paused_) // while paused no time passes, so reading on always gets there
            lateSince_ = Time(-1);
        if (late)
        {
            // Is reading slow all the time, or was this one stall? A long wait before the first late picture is a
            // stall, and then the right picture is not far.
            const bool first = lateSince_ < Time(0);
            if (first && !paused_)
                lateSince_ = took <= kPatience / 2 ? wall - took : wall;
            mustShow = !first && wall - lateSince_ + took > kPatience; // the next one would come after that
            if (!mustShow)
            {
                // The next one is due already, and so are those that wait in the queue.
                while (queued_ > 0 && !queue_[0]->mustShow)
                    DropFront();
                ++numbers_.dropped;
                newestDropped_ = true;
                return;
            }
            lateSince_ = wall;
            if (!sound_)
            {
                numbers_.largestDelay = std::max(numbers_.largestDelay, now - time);
                timerBase_ += now - time;
            }
        }
    }
    source_->CopyPicture(slot.pixels, rowBytes_);
    std::lock_guard lock(mutex_);
    Enqueue(slot, time, mustShow);
}

void Playback::PicturesEnd(Slot& slot, bool broken)
{
    const std::string why = broken ? source_->Problem() : std::string();
    // A pass without a picture would go round for ever.
    const bool again = loop_ && passHasPicture_;
    bool showLast = false;
    {
        std::lock_guard lock(mutex_);
        if (broken)
            Note(why.empty() ? "the file breaks off" : why);
        showLast = !again && newestDropped_;
    }
    if (again)
    {
        if (sound_)
            passPictureFrames_ = TimeToFrames(newestTime_ + period_ - passStart_);
        picturePhase_ = PicturePhase::PassEnded;
        return;
    }

    if (showLast) // no newer one is coming after all
        source_->CopyPicture(slot.pixels, rowBytes_);
    std::lock_guard lock(mutex_);
    if (showLast)
    {
        --numbers_.dropped;
        Enqueue(slot, newestTime_, true);
    }
    pictureEnd_ = newestTime_ + period_;
    broken_ = broken || loop_;
    picturesEnded_ = true;
    picturePhase_ = PicturePhase::Done;
}

bool Playback::ReadSound()
{
    const SampleQueue::Span free = samples_.Free();
    if (soundPhase_ == SoundPhase::Ended)
        return FinishSoundPass();

    if (picturePhase_ == PicturePhase::Done && broken_ && soundRead_ >= TimeToFrames(pictureEnd_))
    {
        TrimTo(TimeToFrames(pictureEnd_));
        return false;
    }
    const bool samePass = nextPassStart_ < 0;
    if (loop_ && samePass && passPictureFrames_ >= 0 &&
        soundRead_ - soundPassStart_ >= passPictureFrames_ + facts_.soundRate / kSeamPerSecond)
    {
        TrimTo(soundPassStart_ + passPictureFrames_);
        NextSoundPass(SoundPhase::Skipping);
        return true;
    }
    if (free.frames == 0)
        return false;

    std::size_t frames = 0;
    switch (source_->ReadSound(free.samples, free.frames, frames))
    {
    case Read::Got:
        if (soundPhase_ == SoundPhase::Reading)
        {
            samples_.Added(frames);
            soundRead_ += static_cast<std::int64_t>(frames);
        }
        break;
    case Read::Again:
        break;
    case Read::End:
    case Read::Broken: // the pictures say so too, when it matters
        if (soundPhase_ == SoundPhase::Skipping)
        {
            soundPhase_ = SoundPhase::Reading;
            break;
        }
        soundPassLength_ = soundRead_ - soundPassStart_;
        soundPhase_ = SoundPhase::Ended;
        if (!loop_)
        {
            std::lock_guard lock(mutex_);
            soundEnded_ = true;
            soundEnd_ = soundRead_;
        }
        break;
    }
    return true;
}

// The sound track is read to its end. Silence follows as long as there are pictures, to keep the clock going.
bool Playback::FinishSoundPass()
{
    const std::size_t room = samples_.Free().frames;
    const std::int64_t before = soundRead_;
    if (!loop_ || picturePhase_ == PicturePhase::Done)
    {
        PadTo(picturePhase_ == PicturePhase::Done ? EndFrame() : INT64_MAX, room);
        return soundRead_ != before;
    }
    if (nextPassStart_ >= 0)
        return false; // a whole pass ahead of the pictures already

    const auto fits = [this](std::int64_t pictures)
    {
        return std::abs(soundPassLength_ - pictures) <=
               std::min<std::int64_t>(facts_.soundRate / kSeamPerSecond, pictures / 2);
    };
    if (passPictureFrames_ >= 0)
    {
        const std::int64_t end = soundPassStart_ + (fits(passPictureFrames_) ? soundPassLength_ : passPictureFrames_);
        TrimTo(end);
        if (soundRead_ >= end)
        {
            NextSoundPass(SoundPhase::Reading);
            return true;
        }
        PadTo(end, room);
    }
    else if (expectedFrames_ > 0 && fits(expectedFrames_))
    {
        NextSoundPass(SoundPhase::Reading);
        return true;
    }
    else
        PadTo(expectedFrames_ > 0 ? soundPassStart_ + expectedFrames_ : INT64_MAX, room);
    return soundRead_ != before;
}

void Playback::PadTo(std::int64_t frame, std::size_t room)
{
    if (frame <= soundRead_)
        return;
    const std::int64_t n = std::min(frame - soundRead_, static_cast<std::int64_t>(room));
    samples_.AddSilence(static_cast<std::size_t>(n));
    soundRead_ += n;
}

// What the output took already cannot be called back.
void Playback::TrimTo(std::int64_t frame)
{
    const std::int64_t n = std::min(soundRead_ - frame, static_cast<std::int64_t>(samples_.Size()));
    if (n <= 0)
        return;
    samples_.RemoveNewest(static_cast<std::size_t>(n));
    soundRead_ -= n;
}

void Playback::NextSoundPass(SoundPhase phase)
{
    nextPassStart_ = soundPassStart_ = soundRead_;
    soundPhase_ = phase;
}
} // namespace septim::movie
