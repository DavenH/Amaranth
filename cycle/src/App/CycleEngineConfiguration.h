#pragma once

class AppConstants;
class Settings;
class SingletonRepo;

namespace CycleEngineConfiguration {
    void prepareDspEnvironment(SingletonRepo* repo);
    void setConstants(AppConstants& constants);
    void setDefaultSettings(Settings& settings);
}
