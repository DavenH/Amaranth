#include <catch2/catch_test_macros.hpp>

#include <App/SingletonAccessor.h>
#include <App/SingletonRepo.h>

TEST_CASE("Registered service names survive growth and external replacement", "[singleton]") {
    SingletonRepo repo;
    SingletonAccessor first(&repo, "external");
    repo.addExternal(&first);
    for (int i = 0; i < 300; ++i) {
        repo.add(new SingletonAccessor(&repo, "service" + juce::String(i)));
    }
    REQUIRE(&repo.get<SingletonAccessor>("external") == &first);
    const auto& readOnly = repo;
    REQUIRE(&readOnly.get<SingletonAccessor>("service10") != &readOnly.get<SingletonAccessor>("service11"));

    SingletonAccessor replacement(&repo, "external");
    repo.addExternal(&replacement);
    REQUIRE(&readOnly.get<SingletonAccessor>(juce::String("external")) == &replacement);
}
