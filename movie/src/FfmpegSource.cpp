// Reads and decodes a file with FFmpeg's public interface, version 5 and later.
#include "septim/movie/OpenFile.h"

#include "Colours.h"
#include "PossibleFacts.h"

#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4244) // in FFmpeg's own headers
#endif
extern "C"
{
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/channel_layout.h>
#include <libavutil/pixdesc.h>
#include <libswscale/swscale.h>
}
#ifdef _MSC_VER
#pragma warning(pop)
#endif

#include <algorithm>
#include <cmath>
#include <deque>
#include <exception>
#include <type_traits>

#if LIBAVCODEC_VERSION_MAJOR < 59
#error "FFmpeg 5 or later is needed"
#endif

namespace septim::movie
{
namespace
{
constexpr AVRational kNanoseconds{1, 1'000'000'000};

// Packets wait here when the file has the sound far from its pictures. A good movie needs a few megabytes at most.
constexpr std::size_t kMaxWaiting = std::size_t{256} << 20;

// A hole in the pictures or in the sound that is longer than kSmallHole must end within the movie, and none is longer than
// kMaxHole. Otherwise the time in the file is damaged, and what comes next follows at once.
constexpr Time kSmallHole = std::chrono::seconds(1);
constexpr Time kMaxHole = std::chrono::minutes(10);

// So that a sum with a time never leaves its type.
constexpr std::int64_t kMaxPts = std::int64_t{1} << 61;
bool GoodPts(std::int64_t pts) { return pts > -kMaxPts && pts < kMaxPts; } // AV_NOPTS_VALUE is not

struct Free
{
    void operator()(AVFormatContext* p) const { avformat_close_input(&p); }
    void operator()(AVCodecContext* p) const { avcodec_free_context(&p); }
    void operator()(AVPacket* p) const { av_packet_free(&p); }
    void operator()(AVFrame* p) const { av_frame_free(&p); }
    void operator()(SwsContext* p) const { sws_freeContext(p); }
};
template <typename T> using Ptr = std::unique_ptr<T, Free>;

std::string ErrorText(int code)
{
    char text[AV_ERROR_MAX_STRING_SIZE] = {};
    av_strerror(code, text, sizeof text);
    return text;
}

int ChannelsOf(const AVCodecContext& c)
{
#if LIBAVUTIL_VERSION_INT >= AV_VERSION_INT(57, 28, 100)
    return c.ch_layout.nb_channels;
#else
    return c.channels;
#endif
}

int ChannelsOf(const AVFrame& f)
{
#if LIBAVUTIL_VERSION_INT >= AV_VERSION_INT(57, 28, 100)
    return f.ch_layout.nb_channels;
#else
    return f.channels;
#endif
}

template <typename T> std::int16_t ToInt16(T v)
{
    if constexpr (std::is_floating_point_v<T>)
    {
        const T scaled = v == v ? v * 32768 : T{0}; // a NaN is silence
        return static_cast<std::int16_t>(std::lrint(std::clamp<T>(scaled, -32768, 32767)));
    }
    else if constexpr (std::is_same_v<T, std::uint8_t>)
        return static_cast<std::int16_t>((v - 128) * 256);
    else
        return static_cast<std::int16_t>(v >> (8 * (sizeof(T) - 2)));
}

template <typename T>
void CopySamples(const AVFrame& f, bool planar, int channels, int first, std::size_t frames, std::int16_t* out,
                 int outs)
{
    for (int c = 0; c < outs; ++c)
    {
        const int from = std::min(c, channels - 1);
        const std::uint8_t* plane = f.extended_data[planar ? from : 0];
        const std::ptrdiff_t step = planar ? 1 : channels;
        const T* in = reinterpret_cast<const T*>(plane) + first * step + (planar ? 0 : from);
        for (std::size_t i = 0; i < frames; ++i)
            out[i * static_cast<std::size_t>(outs) + static_cast<std::size_t>(c)] =
                ToInt16(in[static_cast<std::ptrdiff_t>(i) * step]);
    }
}

// False for a sample format that no movie has.
bool CopySamples(const AVFrame& f, int first, std::size_t frames, std::int16_t* out, int outs)
{
    const auto format = static_cast<AVSampleFormat>(f.format);
    const bool planar = av_sample_fmt_is_planar(format) != 0;
    const int channels = ChannelsOf(f);
    if (channels < 1)
        return false;
    switch (av_get_packed_sample_fmt(format))
    {
    case AV_SAMPLE_FMT_U8:
        CopySamples<std::uint8_t>(f, planar, channels, first, frames, out, outs);
        return true;
    case AV_SAMPLE_FMT_S16:
        CopySamples<std::int16_t>(f, planar, channels, first, frames, out, outs);
        return true;
    case AV_SAMPLE_FMT_S32:
        CopySamples<std::int32_t>(f, planar, channels, first, frames, out, outs);
        return true;
    case AV_SAMPLE_FMT_S64:
        CopySamples<std::int64_t>(f, planar, channels, first, frames, out, outs);
        return true;
    case AV_SAMPLE_FMT_FLT:
        CopySamples<float>(f, planar, channels, first, frames, out, outs);
        return true;
    case AV_SAMPLE_FMT_DBL:
        CopySamples<double>(f, planar, channels, first, frames, out, outs);
        return true;
    default:
        return false;
    }
}

class FfmpegSource : public Source
{
public:
    bool Open(const std::filesystem::path& file, std::string& error);

    const Facts& GetFacts() const override { return facts_; }
    void IgnoreSound() override;
    Read ReadPicture(Time& time) override;
    void CopyPicture(std::uint8_t* pixels, int rowBytes) override;
    Read ReadSound(std::int16_t* samples, std::size_t room, std::size_t& frames) override;
    std::string Problem() const override { return problem_; }

private:
    // One kind of data on its way through its decoder.
    struct Track
    {
        AVStream* stream = nullptr;
        Ptr<AVCodecContext> decoder;
        struct Item
        {
            Ptr<AVPacket> packet; // empty: the end of the file
            bool broken = false;
        };
        std::deque<Item> waiting;
        bool broken = false; // the pass that ends now
    };

    static bool OpenDecoder(Track& track);
    void Demux();
    void EndPass(bool broken);
    int NextPacket(Track& track);
    Read BreakOff(const std::string& why);
    void SoundFrameRead();
    bool GoodHole(Time from, Time to) const;

    // First, so that it is closed last: the tracks point to streams in it.
    Ptr<AVFormatContext> file_;
    Facts facts_;
    bool framesExact_ = false;
    Track pictures_;
    Track sound_;
    bool atEnd_ = false;
    std::size_t waitingBytes_ = 0;
    std::string problem_;

    Ptr<AVFrame> incoming_;
    Ptr<AVFrame> picture_; // read last
    std::int64_t firstPts_ = AV_NOPTS_VALUE;
    std::int64_t passPictures_ = 0;
    Time period_{};
    Time length_{}; // by what the file says, or 0
    Time previous_{};

    Colours colours_;
    Ptr<SwsContext> scaler_; // For what colours_ does not know.
    int scalerSpace_ = -1;
    int scalerRange_ = -1;

    Ptr<AVFrame> samples_;
    int samplesUsed_ = 0;
    std::int64_t silence_ = 0;   // frames still to give before samples_
    std::int64_t soundGiven_ = 0; // frames in this pass
};

bool FfmpegSource::OpenDecoder(Track& track)
{
    const AVCodec* codec = avcodec_find_decoder(track.stream->codecpar->codec_id);
    if (!codec)
        return false;
    track.decoder.reset(avcodec_alloc_context3(codec));
    if (!track.decoder || avcodec_parameters_to_context(track.decoder.get(), track.stream->codecpar) < 0)
        return false;
    track.decoder->pkt_timebase = track.stream->time_base;
    track.decoder->max_pixels = std::int64_t{kMaxSide} * kMaxSide;
    track.decoder->thread_count = 1; // the movie has a thread of its own already
    return avcodec_open2(track.decoder.get(), codec, nullptr) >= 0;
}

bool FfmpegSource::Open(const std::filesystem::path& file, std::string& error)
{
    // "file:" so that a name is never taken for an address, and the list so that a file cannot send us to one.
    const auto name = file.u8string();
    const std::string url = "file:" + std::string(name.begin(), name.end());
    AVDictionary* options = nullptr;
    av_dict_set(&options, "protocol_whitelist", "file", 0);
    AVFormatContext* opened = nullptr;
    int r = avformat_open_input(&opened, url.c_str(), nullptr, &options);
    av_dict_free(&options);
    file_.reset(opened);
    if (r >= 0)
        r = avformat_find_stream_info(file_.get(), nullptr);
    if (r < 0)
    {
        error = ErrorText(r);
        return false;
    }

    for (unsigned i = 0; i < file_->nb_streams; ++i)
    {
        AVStream* s = file_->streams[i];
        const AVMediaType type = s->codecpar->codec_type;
        Track* track = type == AVMEDIA_TYPE_VIDEO && !(s->disposition & AV_DISPOSITION_ATTACHED_PIC) ? &pictures_
                       : type == AVMEDIA_TYPE_AUDIO                                                  ? &sound_
                                                                                                     : nullptr;
        if (track && !track->stream)
            track->stream = s;
        else
            s->discard = AVDISCARD_ALL;
    }
    if (!pictures_.stream)
    {
        error = "no pictures in this file";
        return false;
    }
    if (!OpenDecoder(pictures_))
    {
        error = std::string("no decoder for ") + avcodec_get_name(pictures_.stream->codecpar->codec_id);
        return false;
    }

    const AVStream& s = *pictures_.stream;
    AVRational rate = s.avg_frame_rate.num > 0 ? s.avg_frame_rate : s.r_frame_rate;
    if (rate.num <= 0 || rate.den <= 0)
    {
        error = "no frame rate";
        return false;
    }
    facts_.width = pictures_.decoder->width;
    facts_.height = pictures_.decoder->height;
    facts_.rateNum = rate.num;
    facts_.rateDen = rate.den;
    if (s.nb_frames > 0)
    {
        facts_.frames = s.nb_frames;
        framesExact_ = true;
    }
    else if (s.duration > 0)
    {
        // Bink says its number of pictures as a duration, with one tick for each picture.
        facts_.frames = av_rescale_q(s.duration, s.time_base, av_inv_q(rate));
        framesExact_ = av_cmp_q(s.time_base, av_inv_q(rate)) == 0;
    }
    if (!PossibleFacts(facts_))
    {
        error = kImpossible;
        return false;
    }
    period_ = Time(av_rescale_q(1, av_inv_q(rate), kNanoseconds));
    length_ = LengthByFacts(facts_);

    if (sound_.stream)
    {
        if (OpenDecoder(sound_) && sound_.decoder->sample_rate > 0 && ChannelsOf(*sound_.decoder) > 0)
        {
            facts_.sound = true;
            facts_.soundRate = sound_.decoder->sample_rate;
            facts_.soundChannels = std::min(ChannelsOf(*sound_.decoder), 2);
        }
        else
            IgnoreSound();
    }

    incoming_.reset(av_frame_alloc());
    picture_.reset(av_frame_alloc());
    samples_.reset(av_frame_alloc());
    if (!incoming_ || !picture_ || !samples_)
    {
        error = "out of memory";
        return false;
    }
    return true;
}

void FfmpegSource::IgnoreSound()
{
    if (!sound_.stream)
        return;
    sound_.stream->discard = AVDISCARD_ALL;
    sound_ = Track();
}

// Reads one packet and puts it with its own kind.
void FfmpegSource::Demux()
{
    if (atEnd_)
    {
        // Somebody wants more after the end: the next pass of a loop.
        const std::int64_t start = pictures_.stream->start_time;
        const int r = av_seek_frame(file_.get(), pictures_.stream->index, start == AV_NOPTS_VALUE ? 0 : start,
                                    AVSEEK_FLAG_BACKWARD);
        if (r < 0)
        {
            problem_ = "cannot go back to the start: " + ErrorText(r);
            EndPass(true);
            return;
        }
        atEnd_ = false;
    }

    Ptr<AVPacket> packet(av_packet_alloc());
    const int r = packet ? av_read_frame(file_.get(), packet.get()) : AVERROR(ENOMEM);
    if (r == AVERROR(EAGAIN))
        return;
    if (r < 0)
    {
        if (r != AVERROR_EOF)
            problem_ = "the file breaks off: " + ErrorText(r);
        EndPass(r != AVERROR_EOF);
        return;
    }
    const bool isPicture = packet->stream_index == pictures_.stream->index;
    if (!isPicture && !(sound_.stream && packet->stream_index == sound_.stream->index))
        return;
    if (packet->flags & AV_PKT_FLAG_CORRUPT)
    {
        // Only a part of it is there. A picture made from that would be a bad one.
        if (isPicture)
        {
            problem_ = "the file breaks off inside a picture";
            EndPass(true);
        }
        return;
    }
    waitingBytes_ += static_cast<std::size_t>(packet->size);
    if (waitingBytes_ > kMaxWaiting)
    {
        problem_ = "sound and pictures lie too far apart in the file";
        EndPass(true);
        return;
    }
    (isPicture ? pictures_ : sound_).waiting.push_back({std::move(packet), false});
}

void FfmpegSource::EndPass(bool broken)
{
    atEnd_ = true;
    pictures_.waiting.push_back({nullptr, broken});
    if (sound_.stream)
        sound_.waiting.push_back({nullptr, broken});
}

// Gives the decoder what comes next, or reads on in the file. The result is an error of the decoder.
int FfmpegSource::NextPacket(Track& track)
{
    if (track.waiting.empty())
    {
        Demux();
        return 0;
    }
    const Track::Item item = std::move(track.waiting.front());
    track.waiting.pop_front();
    if (item.packet)
        waitingBytes_ -= static_cast<std::size_t>(item.packet->size);
    else
        track.broken = item.broken;
    return avcodec_send_packet(track.decoder.get(), item.packet.get());
}

Read FfmpegSource::ReadPicture(Time& time)
{
    int r = avcodec_receive_frame(pictures_.decoder.get(), incoming_.get());
    if (r == AVERROR(EAGAIN))
    {
        r = NextPacket(pictures_);
        return r < 0 ? BreakOff(ErrorText(r)) : Read::Again;
    }
    if (r == AVERROR_EOF)
    {
        avcodec_flush_buffers(pictures_.decoder.get());
        const std::int64_t read = passPictures_;
        passPictures_ = 0;
        if (pictures_.broken)
            return Read::Broken;
        if (framesExact_ && read < facts_.frames)
        {
            problem_ = "the file breaks off after " + std::to_string(read) + " of " + std::to_string(facts_.frames) +
                       " pictures";
            return Read::Broken;
        }
        return Read::End;
    }
    if (r < 0)
        return BreakOff(ErrorText(r));
    if (incoming_->flags & AV_FRAME_FLAG_CORRUPT)
        return BreakOff("bad data");

    std::swap(incoming_, picture_);
    const std::int64_t pts = picture_->best_effort_timestamp;
    if (firstPts_ == AV_NOPTS_VALUE && GoodPts(pts))
        firstPts_ = pts;
    const bool first = passPictures_++ == 0;
    time = Time(-1);
    if (GoodPts(pts))
        time = Time(av_rescale_q(pts - firstPts_, pictures_.stream->time_base, kNanoseconds));
    if (first)
        time = GoodHole(Time(0), time) ? std::max(time, Time(0)) : Time(0);
    else if (time <= previous_ || !GoodHole(previous_, time))
        time = previous_ + period_;
    previous_ = time;
    return Read::Got;
}

// A picture that cannot be decoded. Those after it build on it, so the pass ends here, for the sound as well.
Read FfmpegSource::BreakOff(const std::string& why)
{
    problem_ = "picture " + std::to_string(passPictures_ + 1) + " cannot be decoded: " + why;
    passPictures_ = 0;
    avcodec_flush_buffers(pictures_.decoder.get());
    if (pictures_.broken) // it was on its way to the end already
    {
        pictures_.broken = false;
        return Read::Broken;
    }
    bool ended = false;
    while (!pictures_.waiting.empty() && !ended)
    {
        const Track::Item& item = pictures_.waiting.front();
        ended = !item.packet;
        if (item.packet)
            waitingBytes_ -= static_cast<std::size_t>(item.packet->size);
        pictures_.waiting.pop_front();
    }
    if (!ended)
    {
        atEnd_ = true;
        if (sound_.stream)
            sound_.waiting.push_back({nullptr, true});
    }
    return Read::Broken;
}

// FFmpeg has the numbers for each named matrix, times 65536 and for a range of 16 to 235. Without a word about it in the
// file it gives BT.601 (BEHAVIOUR.md, Details).
ColourMatrix MatrixOf(int space, bool fullRange)
{
    const int* const n = sws_getCoefficients(space); // Red from Cr, blue from Cb, green from Cb and from Cr.
    const double part = (fullRange ? 224.0 / 255 : 1.0) / 65536;
    ColourMatrix matrix;
    matrix.black = fullRange ? 0 : 16;
    matrix.scale = fullRange ? 1 : 255.0 / 219;
    matrix.redFromRed = n[0] * part;
    matrix.blueFromBlue = n[1] * part;
    matrix.greenFromBlue = -n[2] * part;
    matrix.greenFromRed = -n[3] * part;
    return matrix;
}

void FfmpegSource::CopyPicture(std::uint8_t* pixels, int rowBytes)
{
    const AVFrame& f = *picture_;
    if (!f.data[0])
        return;
    const auto format = static_cast<AVPixelFormat>(f.format);
    const int range = f.color_range == AVCOL_RANGE_JPEG || format == AV_PIX_FMT_YUVJ420P ? 1 : 0;
    // The usual kind goes our own way: FFmpeg's fast way doubles the colours, which gives dark specks on red edges, and its
    // exact way takes 4 to 6 ms for a picture of 1280x720.
    if (f.width == facts_.width && f.height == facts_.height &&
        (format == AV_PIX_FMT_YUV420P || format == AV_PIX_FMT_YUVA420P || format == AV_PIX_FMT_YUVJ420P))
    {
        const Planes planes{f.width,       f.height,      f.data[0],    f.data[1],
                            f.data[2],     f.linesize[0], f.linesize[1], f.linesize[2]};
        colours_.Convert(planes, MatrixOf(f.colorspace, range != 0), pixels, rowBytes);
        return;
    }
    SwsContext* const before = scaler_.get();
    scaler_.reset(sws_getCachedContext(scaler_.release(), f.width, f.height, format, facts_.width, facts_.height,
                                       AV_PIX_FMT_BGRA, SWS_BILINEAR, nullptr, nullptr, nullptr));
    if (!scaler_)
        return;
    if (scaler_.get() != before || scalerSpace_ != f.colorspace || scalerRange_ != range)
    {
        // Without a word about it in the file this gives BT.601 (BEHAVIOUR.md, Details).
        const int* matrix = sws_getCoefficients(f.colorspace);
        sws_setColorspaceDetails(scaler_.get(), matrix, range, matrix, 1, 0, 1 << 16, 1 << 16);
        scalerSpace_ = f.colorspace;
        scalerRange_ = range;
    }
    std::uint8_t* const out[4] = {pixels, nullptr, nullptr, nullptr};
    const int outStride[4] = {rowBytes, 0, 0, 0};
    sws_scale(scaler_.get(), f.data, f.linesize, 0, f.height, out, outStride);

    const AVPixFmtDescriptor* d = av_pix_fmt_desc_get(format);
    if (d && (d->flags & AV_PIX_FMT_FLAG_ALPHA))
        for (int y = 0; y < facts_.height; ++y)
            for (int x = 0; x < facts_.width; ++x)
                pixels[static_cast<std::ptrdiff_t>(y) * rowBytes + x * 4 + 3] = 255;
}

Read FfmpegSource::ReadSound(std::int16_t* samples, std::size_t room, std::size_t& frames)
{
    const std::size_t channels = static_cast<std::size_t>(facts_.soundChannels);
    if (silence_ > 0)
    {
        frames = static_cast<std::size_t>(std::min(silence_, static_cast<std::int64_t>(room)));
        std::fill_n(samples, frames * channels, std::int16_t{0});
        silence_ -= static_cast<std::int64_t>(frames);
        soundGiven_ += static_cast<std::int64_t>(frames);
        return Read::Got;
    }
    if (samplesUsed_ < samples_->nb_samples)
    {
        frames = std::min(static_cast<std::size_t>(samples_->nb_samples - samplesUsed_), room);
        if (!CopySamples(*samples_, samplesUsed_, frames, samples, facts_.soundChannels))
            std::fill_n(samples, frames * channels, std::int16_t{0});
        samplesUsed_ += static_cast<int>(frames);
        soundGiven_ += static_cast<std::int64_t>(frames);
        return Read::Got;
    }

    const int r = avcodec_receive_frame(sound_.decoder.get(), samples_.get());
    samplesUsed_ = 0;
    if (r == 0)
        SoundFrameRead();
    else if (r == AVERROR_EOF)
    {
        avcodec_flush_buffers(sound_.decoder.get());
        soundGiven_ = 0;
        return sound_.broken ? Read::Broken : Read::End;
    }
    else
        NextPacket(sound_); // a bad packet is left out; the time of the next one shows the hole
    return Read::Again;
}

bool FfmpegSource::GoodHole(Time from, Time to) const
{
    if (to <= from) // Also what FFmpeg says when a time is too large for it.
        return false;
    const Time hole = to - from;
    return hole <= kSmallHole || (hole <= kMaxHole && (length_ == Time(0) || to <= length_ + kSmallHole));
}

// Keeps the sound at its own time: silence for a hole, and nothing from before the first picture.
void FfmpegSource::SoundFrameRead()
{
    const std::int64_t pts = samples_->best_effort_timestamp;
    if (!GoodPts(pts))
        return;
    const AVRational tick{1, facts_.soundRate};
    const std::int64_t first =
        firstPts_ == AV_NOPTS_VALUE ? 0 : av_rescale_q(firstPts_, pictures_.stream->time_base, tick);
    const std::int64_t due = av_rescale_q(pts, sound_.stream->time_base, tick);
    if (!GoodPts(due) || !GoodPts(first))
        return;
    const std::int64_t off = due - first - soundGiven_;
    const std::int64_t allowed = facts_.soundRate / 50; // less than any packet, more than a rounded time is off
    if (off > allowed)
    {
        const auto timeOf = [&](std::int64_t frames) { return Time(av_rescale_q(frames, tick, kNanoseconds)); };
        if (GoodHole(timeOf(soundGiven_), timeOf(due - first)))
            silence_ = off;
    }
    else if (off < -allowed)
        samplesUsed_ = static_cast<int>(std::min<std::int64_t>(-off, samples_->nb_samples));
}
} // namespace

std::unique_ptr<Source> OpenFile(const std::filesystem::path& file, std::string& error)
{
    try
    {
        error.clear();
        auto source = std::make_unique<FfmpegSource>();
        if (!source->Open(file, error))
            return nullptr;
        return source;
    }
    catch (const std::exception& e) // out of memory, or a name that is no text
    {
        error = e.what();
        return nullptr;
    }
}
} // namespace septim::movie
