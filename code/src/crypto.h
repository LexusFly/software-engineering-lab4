// Copyright (c) 2026 Ling Zhihao. All rights reserved.
//
// 口令散列、姓名加密与验证码生成，对应 REQ-016 / REQ-017 / REQ-024。

#ifndef CODE_SRC_CRYPTO_H_
#define CODE_SRC_CRYPTO_H_

#include <cstddef>
#include <string>

namespace ticket {

// 标准 SHA-256，返回 64 位小写十六进制串。
std::string Sha256Hex(const std::string& data);

// 密码散列：sha256(salt + ":" + password)，与盐一起存库。
std::string MakeSalt();
std::string HashPassword(const std::string& password, const std::string& salt);

// 姓名加密（REQ-017）：密钥流异或，密文形如 "nonce:cipher"，
// 仅管理员与本人可解密查看。
std::string EncryptName(const std::string& plain, const std::string& key);
bool DecryptName(const std::string& cipher, const std::string& key,
                 std::string* out);

// 姓名加密使用的应用级密钥。
const std::string& NameKey();

// 展示用脱敏：两字姓名保留首字，其余用 * 代替。
std::string MaskName(const std::string& name);

// 随机验证码（REQ-016），由大小写字母与数字组成。
std::string RandomTicketCode(std::size_t length);

}  // namespace ticket

#endif  // CODE_SRC_CRYPTO_H_
