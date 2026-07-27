#include "security/PasswordHasher.h"

#include <iostream>
#include <string>

int main()
{
	myhttp::PasswordHasher passwordHasher;

	if(!passwordHasher.isReady())
	{
		std::cerr << "initialized failed: "
			<< passwordHasher.lastError() << '\n';
		return 1;
	}

	const std::string password = "development-password-123";
	const auto firstHash = passwordHasher.hashPassword(password);

	if(!firstHash)
	{
		std::cerr << "first hash failed: " << passwordHasher.lastError() << '\n';
		return 2;
	}

	const auto secondHash = passwordHasher.hashPassword(password);
	if(!secondHash)
	{
		std::cerr << "second hash failed: " << passwordHasher.lastError() << '\n';
		return 3;
	}

	if(*firstHash == *secondHash)
	{
		std::cerr << "hashes should differ because salts are random\n";
		return 4;
	}

	if(!passwordHasher.verifyPassword(password, *firstHash))
	{
		std::cerr << "correct password was rejected\n";
		return 5;
	}
	if(passwordHasher.verifyPassword("wrong-password", *firstHash))
	{
		std::cerr << "wrong password was accepted\n";
		return 6;
	}

	std::cout << "generated_hash=" << *firstHash << '\n';
	std::cout << "password hasher test passed\n";

	return 0;
}

