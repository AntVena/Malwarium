#include "core/net/pcap.h"

#include "core/net/wire_field.h"

namespace mal {

void writePcapGlobalHeader(uint8_t out[kPcapGlobalHeaderLen], uint32_t snaplen,
                           uint32_t linkType) {
    writeU32(out + 0, kPcapMagic);
    writeU16(out + 4, kPcapVersionMajor);
    writeU16(out + 6, kPcapVersionMinor);
    writeU32(out + 8, 0);          // thiszone: GMT-to-local offset, always 0
    writeU32(out + 12, 0);         // sigfigs: timestamp accuracy, always 0
    writeU32(out + 16, snaplen);   // max captured length per packet
    writeU32(out + 20, linkType);  // data link type (105 = IEEE 802.11)
}

void writePcapRecordHeader(uint8_t out[kPcapRecordHeaderLen], uint32_t tsSec,
                           uint32_t tsUsec, uint32_t inclLen, uint32_t origLen) {
    writeU32(out + 0, tsSec);
    writeU32(out + 4, tsUsec);
    writeU32(out + 8, inclLen);    // bytes of this record actually present in the file
    writeU32(out + 12, origLen);   // length this packet had on the wire
}

bool PcapWriter::begin(PcapSink& sink) {
    if (begun_) return true;
    uint8_t hdr[kPcapGlobalHeaderLen];
    writePcapGlobalHeader(hdr, snaplen_, kPcapLinkTypeIEEE80211);
    if (!sink.write(hdr, sizeof(hdr))) return false;
    bytes_ += sizeof(hdr);
    begun_ = true;
    return true;
}

bool PcapWriter::writeFrame(PcapSink& sink, const CapturedFrame& frame, uint32_t tsSec,
                            uint32_t tsUsec) {
    if (!begun_ || frame.bytes == nullptr) return false;
    const uint32_t incl = frame.held > snaplen_ ? snaplen_ : frame.held;
    uint8_t rec[kPcapRecordHeaderLen];
    writePcapRecordHeader(rec, tsSec, tsUsec, incl, frame.onAir);
    if (!sink.write(rec, sizeof(rec))) return false;
    if (incl > 0 && !sink.write(frame.bytes, incl)) return false;
    bytes_ += sizeof(rec) + incl;
    ++frames_;
    return true;
}

} // namespace mal
