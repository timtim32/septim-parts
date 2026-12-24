// A stand-in for the graphics card, for tests and tools: carries out what the store says, and notes every step that a
// real card could not bear.
#ifndef SEPTIM_PICTURE_STORE_TABLE_H
#define SEPTIM_PICTURE_STORE_TABLE_H

#include "septim/picture-store/Store.h"

#include <algorithm>
#include <map>
#include <string>
#include <vector>

class Table
{
public:
    explicit Table(std::uint64_t bytes) : room(bytes) {}

    std::vector<std::string> faults;
    std::uint64_t bytes = 0;
    std::uint64_t makes = 0, throws = 0, fills = 0, waits = 0;
    std::uint64_t over = 0; // The most that pictures of 1 x 1 went over the room. Nothing else may.

    struct Image
    {
        septim::picture_store::Id picture;
        septim::picture_store::Shape shape;
        std::uint64_t used;    // The time at which the card last had to do with it.
        std::uint64_t drawnIn; // A frame; 0 for none.
        bool standIn;
        std::uint32_t skipped;
    };
    std::map<std::uint32_t, Image> images;
    std::map<septim::picture_store::Id, std::uint32_t> present; // Which image a picture has.

    void StartFrame(std::uint64_t n)
    {
        ends[frame] = time++;
        frame = n;
    }
    void CardDone(std::uint64_t n)
    {
        for (const auto& e : ends)
            if (e.first <= n)
                done = std::max(done, e.second);
    }

    void Do(const septim::picture_store::Thing& t)
    {
        using septim::picture_store::Do;
        const auto image = images.find(t.image);
        const std::string name = "image " + std::to_string(t.image) + " in frame " + std::to_string(frame);
        if (t.what != Do::Make && t.what != Do::ThrowAway)
            thrown = septim::picture_store::NO_PICTURE;
        switch (t.what)
        {
        case Do::Make:
            Note(image == images.end(), name + " is made twice");
            images[t.image] = {t.picture, t.shape, time, 0, t.standIn, t.skipped};
            present[t.picture] = t.image;
            bytes += septim::picture_store::BytesOf(t.shape);
            if (t.standIn)
                over = std::max(over, bytes - std::min(bytes, room));
            else
                // When those of 1 x 1 are over the room, a picture may still make place for a smaller one of itself.
                Note(bytes <= room || (thrown == t.picture && septim::picture_store::BytesOf(t.shape) < thrownBytes),
                     name + " does not fit");
            thrown = septim::picture_store::NO_PICTURE;
            ++makes;
            break;
        case Do::Fill:
            Note(image != images.end() && present[t.picture] == t.image && !image->second.standIn,
                 name + " is filled, and is not there");
            if (image != images.end())
                image->second.used = time;
            ++fills;
            break;
        case Do::ThrowAway:
            if (!Note(image != images.end(), name + " is thrown away, and is not there"))
                return;
            Note(image->second.used <= done, name + " is thrown away while the card uses it");
            Note(image->second.drawnIn != frame, name + " is thrown away, and this frame drew with it");
            thrown = t.picture;
            thrownBytes = septim::picture_store::BytesOf(image->second.shape);
            bytes -= thrownBytes;
            if (present[t.picture] == t.image)
                present.erase(t.picture);
            images.erase(image);
            ++throws;
            break;
        case Do::Wait:
            Note(t.frame <= frame, "a wait for a frame that has not begun");
            if (t.frame == frame)
                done = time++;
            else
            {
                Note(ends.count(t.frame) > 0, "a wait for a frame that never was");
                CardDone(t.frame);
            }
            ++waits;
            break;
        case Do::ReadBack:
            Note(image != images.end(), name + " is read back, and is not there");
            break;
        }
    }

    // Draws with a picture. It must be there.
    void Draw(septim::picture_store::Id picture)
    {
        const auto p = present.find(picture);
        if (!Note(p != present.end(), "a draw with a picture that is not there, in frame " + std::to_string(frame)))
            return;
        Image& i = images[p->second];
        i.used = time;
        i.drawnIn = frame;
    }

    void Compare(const septim::picture_store::Totals& t)
    {
        Note(t.cardBytes == bytes,
             "the book says " + std::to_string(t.cardBytes) + " bytes, and there are " + std::to_string(bytes));
    }

private:
    bool Note(bool good, const std::string& fault)
    {
        if (!good && faults.size() < 20)
            faults.push_back(fault);
        return good;
    }

    std::uint64_t room, frame = 0, time = 1, done = 0;
    septim::picture_store::Id thrown = septim::picture_store::NO_PICTURE; // By the step just before this one.
    std::uint64_t thrownBytes = 0;
    std::map<std::uint64_t, std::uint64_t> ends;
};

#endif
