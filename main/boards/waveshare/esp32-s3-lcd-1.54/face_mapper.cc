#include "face_mapper.h"

namespace {

bool Equals(std::string_view name, std::string_view expected) { return name == expected; }

}  // namespace

FaceId MapServerEmotion(std::string_view name) {
    if (name.empty()) {
        return FaceId::kNeutral;
    }
    if (Equals(name, "happy") || Equals(name, "laughing") || Equals(name, "funny") ||
        Equals(name, "silly")) {
        return FaceId::kHappy;
    }
    if (Equals(name, "sad")) {
        return FaceId::kSad;
    }
    if (Equals(name, "crying")) {
        return FaceId::kCry;
    }
    if (Equals(name, "angry")) {
        return FaceId::kAngry;
    }
    if (Equals(name, "surprised") || Equals(name, "shocked") || Equals(name, "warning") ||
        Equals(name, "cancel") || Equals(name, "cloud_off")) {
        return FaceId::kSurprise;
    }
    if (Equals(name, "loving") || Equals(name, "kissy")) {
        return FaceId::kLove;
    }
    if (Equals(name, "embarrassed")) {
        return FaceId::kShy;
    }
    if (Equals(name, "thinking") || Equals(name, "confused")) {
        return FaceId::kThink;
    }
    if (Equals(name, "winking")) {
        return FaceId::kWink;
    }
    if (Equals(name, "sleepy")) {
        return FaceId::kSleep;
    }
    if (Equals(name, "delicious")) {
        return FaceId::kYum;
    }
    // neutral / cool / confident / relaxed / robot_2 / unknown
    return FaceId::kNeutral;
}

const char* FaceIdName(FaceId face) {
    switch (face) {
        case FaceId::kNeutral:
            return "neutral";
        case FaceId::kHappy:
            return "happy";
        case FaceId::kSad:
            return "sad";
        case FaceId::kCry:
            return "cry";
        case FaceId::kAngry:
            return "angry";
        case FaceId::kSurprise:
            return "surprise";
        case FaceId::kLove:
            return "love";
        case FaceId::kShy:
            return "shy";
        case FaceId::kThink:
            return "think";
        case FaceId::kWink:
            return "wink";
        case FaceId::kSleep:
            return "sleep";
        case FaceId::kYum:
            return "yum";
        case FaceId::kDizzy:
            return "dizzy";
        case FaceId::kListen:
            return "listen";
        case FaceId::kSpeak:
            return "speak";
    }
    return "neutral";
}

bool IsServerEmotionName(std::string_view name) {
    static constexpr std::string_view kNames[] = {
        "neutral", "happy",       "laughing",  "funny",     "sad",      "angry",   "crying",
        "loving",  "embarrassed", "surprised", "shocked",   "thinking", "winking", "cool",
        "relaxed", "delicious",   "kissy",     "confident", "sleepy",   "silly",   "confused",
    };
    for (auto known : kNames) {
        if (name == known) {
            return true;
        }
    }
    return false;
}
