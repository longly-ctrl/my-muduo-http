#include "http/Middleware.h"

#include <iostream>
#include <string>
#include <vector>

int main()
{
	myhttp::MiddlewareChain chain;

	std::vector<std::string> events;

	chain.use([&events](const myhttp::HttpRequest&, myhttp::HttpResponse&, const myhttp::MiddlewareChain::Next& next)
			{
				events.push_back("A before");
				next();
				events.push_back("A after");
				});
	chain.use([&events](const myhttp::HttpRequest&, myhttp::HttpResponse&, const myhttp::MiddlewareChain::Next& next)
			{
				events.push_back("B before");
				next();
				events.push_back("B after");
				});
	myhttp::HttpRequest request;
	myhttp::HttpResponse response;

	chain.run(request, response, [&events](const myhttp::HttpRequest&, myhttp::HttpResponse&)
			{
				events.push_back("endpoint");
				});
	const std::vector<std::string> expected{
		"A before",
		"B before",
		"endpoint",
		"B after",
		"A after"
	};

	for(const std::string& event : events)
	{
		std::cout << event << '\n';
	}
	if(events != expected)
	{
		std::cerr << "middleware execution order is incorrect\n";
		return 1;
	}
	std::cout << "middleware test passed\n";
	return 0;
}
