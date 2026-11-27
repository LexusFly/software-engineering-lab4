// Copyright (c) 2026 Ling Zhihao. All rights reserved.
//
// SHA-256、密码散列、姓名加密与验证码生成实现。

#include "src/crypto.h"

#include <cstdint>
#include <cstring>
#include <random>
#include <string>
#include <vector>

namespace ticket {
namespace {

std::uint32_t RotateRight(std::uint32_t value, int bits) {
  return (value >> bits) | (value << (32 - bits));
}

// 对 64 字节分块做一轮压缩，状态在 hash[8] 中就地更新。
void CompressBlock(const std::uint8_t* block, std::uint32_t* hash) {
  static const std::uint32_t kRound[64] = {
      0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1,
      0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3,
      0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786,
      0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
      0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147,
      0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13,
      0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b,
      0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
      0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a,
      0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208,
      0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
  std::uint32_t w[64];
  for (int i = 0; i < 16; ++i) {
    w[i] = (static_cast<std::uint32_t>(block[i * 4]) << 24) |
           (static_cast<std::uint32_t>(block[i * 4 + 1]) << 16) |
           (static_cast<std::uint32_t>(block[i * 4 + 2]) << 8) |
           static_cast<std::uint32_t>(block[i * 4 + 3]);
  }
  for (int i = 16; i < 64; ++i) {
    std::uint32_t s0 = RotateRight(w[i - 15], 7) ^ RotateRight(w[i - 15], 18) ^
                       (w[i - 15] >> 3);
    std::uint32_t s1 = RotateRight(w[i - 2], 17) ^ RotateRight(w[i - 2], 19) ^
                       (w[i - 2] >> 10);
    w[i] = w[i - 16] + s0 + w[i - 7] + s1;
  }
  std::uint32_t a = hash[0];
  std::uint32_t b = hash[1];
  std::uint32_t c = hash[2];
  std::uint32_t d = hash[3];
  std::uint32_t e = hash[4];
  std::uint32_t f = hash[5];
  std::uint32_t g = hash[6];
  std::uint32_t h = hash[7];
  for (int i = 0; i < 64; ++i) {
    std::uint32_t s1 =
        RotateRight(e, 6) ^ RotateRight(e, 11) ^ RotateRight(e, 25);
    std::uint32_t ch = (e & f) ^ ((~e) & g);
    std::uint32_t temp1 = h + s1 + ch + kRound[i] + w[i];
    std::uint32_t s0 =
        RotateRight(a, 2) ^ RotateRight(a, 13) ^ RotateRight(a, 22);
    std::uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
    std::uint32_t temp2 = s0 + maj;
    h = g;
    g = f;
    f = e;
    e = d + temp1;
    d = c;
    c = b;
    b = a;
    a = temp1 + temp2;
  }
  hash[0] += a;
  hash[1] += b;
  hash[2] += c;
  hash[3] += d;
  hash[4] += e;
  hash[5] += f;
  hash[6] += g;
  hash[7] += h;
}

std::string ToHex(const std::uint8_t* data, std::size_t size) {
  static const char kDigits[] = "0123456789abcdef";
  std::string out;
  out.reserve(size * 2);
  for (std::size_t i = 0; i < size; ++i) {
    out.push_back(kDigits[data[i] >> 4]);
    out.push_back(kDigits[data[i] & 0x0f]);
  }
  return out;
}

std::mt19937_64& Generator() {
  static std::mt19937_64 engine((std::random_device())());
  return engine;
}

// 固定应用密钥，实际部署时从配置文件或环境变量读取。
const char kNameKey[] = "lab3-name-key-2026";

}  // namespace

std::string Sha256Hex(const std::string& data) {
  std::uint32_t hash[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
                           0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
  std::vector<std::uint8_t> block(data.begin(), data.end());
  std::uint64_t bit_length = static_cast<std::uint64_t>(data.size()) * 8;
  block.push_back(0x80);
  while (block.size() % 64 != 56) block.push_back(0x00);
  for (int i = 7; i >= 0; --i) {
    block.push_back(static_cast<std::uint8_t>((bit_length >> (i * 8)) & 0xff));
  }
  for (std::size_t offset = 0; offset < block.size(); offset += 64) {
    CompressBlock(&block[offset], hash);
  }
  std::uint8_t digest[32];
  for (int i = 0; i < 8; ++i) {
    digest[i * 4] = static_cast<std::uint8_t>(hash[i] >> 24);
    digest[i * 4 + 1] = static_cast<std::uint8_t>(hash[i] >> 16);
    digest[i * 4 + 2] = static_cast<std::uint8_t>(hash[i] >> 8);
    digest[i * 4 + 3] = static_cast<std::uint8_t>(hash[i]);
  }
  return ToHex(digest, sizeof(digest));
}

std::string MakeSalt() {
  std::uint8_t raw[16];
  std::uniform_int_distribution<int> dist(0, 255);
  for (auto& byte : raw) byte = static_cast<std::uint8_t>(dist(Generator()));
  return ToHex(raw, sizeof(raw));
}

std::string HashPassword(const std::string& password, const std::string& salt) {
  return Sha256Hex(salt + ":" + password);
}

std::string EncryptName(const std::string& plain, const std::string& key) {
  const std::string nonce = MakeSalt().substr(0, 16);
  std::vector<std::uint8_t> cipher(plain.size());
  // 密文长度超过 64 字节时，继续用上一段摘要做密钥流。
  std::string seed = key + ":" + nonce;
  std::string stream;
  while (stream.size() < plain.size()) {
    stream += Sha256Hex(seed);
    seed = stream;
  }
  for (std::size_t i = 0; i < plain.size(); ++i) {
    cipher[i] = static_cast<std::uint8_t>(plain[i] ^
                                          static_cast<std::uint8_t>(stream[i]));
  }
  return nonce + ":" + ToHex(cipher.data(), cipher.size());
}

bool DecryptName(const std::string& cipher, const std::string& key,
                 std::string* out) {
  const std::size_t pos = cipher.find(':');
  if (pos == std::string::npos) return false;
  const std::string nonce = cipher.substr(0, pos);
  const std::string body = cipher.substr(pos + 1);
  if (body.size() % 2 != 0) return false;
  std::string seed = key + ":" + nonce;
  std::string stream;
  const std::size_t length = body.size() / 2;
  while (stream.size() < length) {
    stream += Sha256Hex(seed);
    seed = stream;
  }
  out->clear();
  for (std::size_t i = 0; i < length; ++i) {
    const int high = body[i * 2] <= '9' ? body[i * 2] - '0'
                                        : (body[i * 2] | 0x20) - 'a' + 10;
    const int low = body[i * 2 + 1] <= '9'
                        ? body[i * 2 + 1] - '0'
                        : (body[i * 2 + 1] | 0x20) - 'a' + 10;
    out->push_back(
        static_cast<char>(static_cast<std::uint8_t>(high * 16 + low) ^
                          static_cast<std::uint8_t>(stream[i])));
  }
  return true;
}

const std::string& NameKey() {
  static const std::string key = kNameKey;
  return key;
}

std::string MaskName(const std::string& name) {
  if (name.empty()) return "**";
  // 按 UTF-8 首字节判断一个汉字的字节数，避免把多字节字符切坏。
  std::size_t first_bytes = 1;
  const unsigned char lead = static_cast<unsigned char>(name[0]);
  if ((lead & 0x80) == 0x00) {
    first_bytes = 1;
  } else if ((lead & 0xe0) == 0xc0) {
    first_bytes = 2;
  } else if ((lead & 0xf0) == 0xe0) {
    first_bytes = 3;
  } else {
    first_bytes = 4;
  }
  if (first_bytes > name.size()) first_bytes = 1;
  int characters = 0;
  for (std::size_t i = 0; i < name.size(); ++i) {
    if ((static_cast<unsigned char>(name[i]) & 0xc0) != 0x80) ++characters;
  }
  std::string out = name.substr(0, first_bytes);
  for (int i = 1; i < characters; ++i) out += '*';
  return out;
}

std::string RandomTicketCode(std::size_t length) {
  static const char kAlphabet[] =
      "ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnopqrstuvwxyz23456789";
  std::uniform_int_distribution<std::size_t> dist(0, sizeof(kAlphabet) - 2);
  std::string out;
  out.reserve(length);
  for (std::size_t i = 0; i < length; ++i) {
    out.push_back(kAlphabet[dist(Generator())]);
  }
  return out;
}

}  // namespace ticket
