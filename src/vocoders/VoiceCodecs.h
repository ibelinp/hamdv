//=========================================================================
// Name:            VoiceCodecs.h
// Purpose:         How each mode in src/vocoders is opened. nullptr if its
//                  weights can't be used.
//
// License:         BSD 2-clause, as the rest of FreeDV.
//=========================================================================

#ifndef VOCODERS__VOICE_CODECS_H
#define VOCODERS__VOICE_CODECS_H

#include <memory>
#include <string>

class IRadeReceiver;
class IVoiceCodec;

std::unique_ptr<IVoiceCodec> OpenNoraV2Codec(std::string const& weightsPath);
std::unique_ptr<IVoiceCodec> OpenNoraV1Codec(std::string const& weightsPath);
std::unique_ptr<IVoiceCodec> OpenPaceCodec(std::string const& weightsPath);
std::unique_ptr<IVoiceCodec> OpenMondrianCodec(std::string const& weightsPath);
std::unique_ptr<IVoiceCodec> OpenEscherCodec(std::string const& weightsPath);

std::unique_ptr<IRadeReceiver> OpenRadeV2N4ipReceiver(std::string const& weightsPath);

#endif // VOCODERS__VOICE_CODECS_H
