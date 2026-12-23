#ifndef FACE_MAPPER_H
#define FACE_MAPPER_H

#include <string_view>

// Device-local faces. Server llm.emotion names never include listen/speak/dizzy.
enum class FaceId {
    kNeutral,
    kHappy,
    kSad,
    kCry,
    kAngry,
    kSurprise,
    kLove,
    kShy,
    kThink,
    kWink,
    kSleep,
    kYum,
    kDizzy,
    kListen,
    kSpeak,
};

FaceId MapServerEmotion(std::string_view name);
const char* FaceIdName(FaceId face);
bool IsServerEmotionName(std::string_view name);

#endif  // FACE_MAPPER_H
