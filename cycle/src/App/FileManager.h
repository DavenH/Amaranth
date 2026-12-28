#pragma once

#include "JuceHeader.h"
#include <App/SingletonAccessor.h>
#include "CyclePresetFileCommands.h"
#include "Dialogs.h"

class PitchedSample;

class FileManager :
		public SingletonAccessor {
public:
	explicit FileManager(SingletonRepo* repo);
	void unloadWav(bool);
	void loadPendingItem();
	CyclePresetFileCommands::Result saveCurrentPreset();
	bool openCurrentPreset(InputStream* state = nullptr);
	void openDefaultPreset();
	File findFactoryPresetFile(const String& presetName) const;
	void openFactoryPreset(const String& presetName);
	bool openPreset(const File& file);
	void doPostPresetLoad();
	void revertCurrentPreset();
	bool canSaveOverCurrentPreset();

	bool openWave(const File& file, Dialogs::OpenWaveInvoker invoker, int defaultNote = -1);
	void doPostWaveLoad(Dialogs::OpenWaveInvoker invoker);
	bool loadWavePitchEnvelope(PitchedSample* sample);
	bool saveWavePitchEnvelope(PitchedSample* sample);

	//void launchCheatsheetDocument();
	//void launchHelp();
	//void launchTutorials();

	void setCurrentPresetName(const String& str) { pendingPresetPath = str; }
	const String& getCurrentPresetName() const;
	void setOpenDefaultPreset(bool should) 		 { shouldOpenDefaultPreset = should; }

	static void revertCallback(int returnId, SingletonRepo* repo);
private:
	bool shouldOpenDefaultPreset;

    String restoredProgramPath;
	String pendingPresetPath;
	String defaultPresetName;
};
