#include "security/PasswordHasher.h"

#include <sodium.h>

#include <array>

namespace myhttp
{
	PasswordHasher::PasswordHasher()
	{
		if(sodium_init() < 0)
		{
			lastError_ = "sodium_init failed";
			return;
		}
		ready_ = true;
	}
	
	bool PasswordHasher::isReady() const
	{
		return ready_;
	}

	std::optional<std::string> PasswordHasher::hashPassword(const std::string& password)
	{
		lastError_.clear();
		if(!ready_)
		{
			lastError_ = "password hasher is not initialized";
			return std::nullopt;
		}

		if(password.size() > crypto_pwhash_PASSWD_MAX)
		{
			lastError_ = "password is too long";
			return std::nullopt;
		}

		std::array<char, crypto_pwhash_STRBYTES> encodedHash{};

		const int result = crypto_pwhash_str(encodedHash.data(),
				password.data(),
				static_cast<unsigned long long>(password.size()),
				crypto_pwhash_OPSLIMIT_INTERACTIVE,
				crypto_pwhash_MEMLIMIT_INTERACTIVE);

		if(result != 0)
		{
			lastError_ = "password hashing failed";
			return std::nullopt;
		}

		return std::string(encodedHash.data());
	}

	bool PasswordHasher::verifyPassword(const std::string& password, const std::string& encodedHash)
	{
		lastError_.clear();
		if(!ready_)
		{
			lastError_ = "password hasher is not initialized";
			return false;
		}

		if(password.size() > crypto_pwhash_PASSWD_MAX)
		{
			return false;
		}

		if(encodedHash.empty() || encodedHash.size() >= crypto_pwhash_STRBYTES)
		{
			lastError_ = "invalid encoded password hash";
			return false;
		}

		const int rehashStatus = crypto_pwhash_str_needs_rehash(
				encodedHash.c_str(),
				crypto_pwhash_OPSLIMIT_INTERACTIVE,
				crypto_pwhash_MEMLIMIT_INTERACTIVE);

		if(rehashStatus < 0)
		{
			lastError_ = "invalid encoded password hash";
			return false;
		}

		return crypto_pwhash_str_verify(encodedHash.c_str(),
				password.data(),
				static_cast<unsigned long long>(password.size())) == 0;
	}

	const std::string& PasswordHasher::lastError() const 
	{
		return lastError_;
	}

}
