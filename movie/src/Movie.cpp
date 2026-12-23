#include "septim/movie/Movie.h"

#include "Playback.h"

#include <condition_variable>
#include <exception>
#include <thread>

namespace septim::movie
{
struct Movie::Impl
{
    std::unique_ptr<Playback> playback;

    std::mutex mutex;
    std::condition_variable changed;
    bool wake = false;
    bool closing = false;
    std::thread thread; // the only one this part starts

    ~Impl()
    {
        if (!thread.joinable())
            return;
        {
            std::lock_guard lock(mutex);
            closing = true;
        }
        changed.notify_one();
        thread.join();
    }

    void Wake()
    {
        {
            std::lock_guard lock(mutex);
            wake = true;
        }
        changed.notify_one();
    }

    void Run()
    {
        for (;;)
        {
            Playback::Work work = Playback::Work::Wait;
            try
            {
                work = playback->Step();
            }
            catch (const std::exception& e)
            {
                playback->Fail(e.what()); // out of memory
            }
            std::unique_lock lock(mutex);
            const auto ready = [this] { return wake || closing; };
            if (work == Playback::Work::Soon)
                changed.wait_for(lock, std::chrono::milliseconds(5), ready);
            else if (work == Playback::Work::Wait)
                changed.wait(lock, ready);
            if (closing)
                return;
            wake = false;
        }
    }
};

std::unique_ptr<Movie> Movie::Open(std::unique_ptr<Source> source, const Options& options, std::string& error)
{
    try
    {
        if (!source) // OpenFile failed, and `error` may hold its reason
        {
            if (error.empty())
                error = "no source";
            return nullptr;
        }
        error.clear();
        auto impl = std::make_unique<Impl>();
        impl->playback = Playback::Open(std::move(source), options, error);
        if (!impl->playback)
            return nullptr;
        Impl* p = impl.get();
        std::unique_ptr<Movie> movie(new Movie(std::move(impl)));
        p->thread = std::thread([p] { p->Run(); });
        return movie;
    }
    catch (const std::exception& e) // out of memory, or no thread to be had
    {
        error = e.what();
        return nullptr;
    }
}

Movie::Movie(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}
Movie::~Movie() = default;

const Facts& Movie::GetFacts() const { return impl_->playback->GetFacts(); }
bool Movie::PictureDue() { return impl_->playback->PictureDue(); }

Picture Movie::TakePicture()
{
    const Picture picture = impl_->playback->TakePicture();
    impl_->Wake();
    return picture;
}

void Movie::Pause() { impl_->playback->Pause(); }

void Movie::Resume()
{
    impl_->playback->Resume();
    impl_->Wake();
}

bool Movie::Finished() { return impl_->playback->Finished(); }
Numbers Movie::GetNumbers() { return impl_->playback->GetNumbers(); }
std::string Movie::Problem() { return impl_->playback->Problem(); }
} // namespace septim::movie
