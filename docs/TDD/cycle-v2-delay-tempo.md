# Cycle 2 delay tempo

Cycle 2 previously prepared its delay at 120 BPM for every pattern. In the
standalone target the selected pattern supplies the clock. Movie export uses
the job's pattern snapshot. External DAW transport is outside this target.

## Contract and ownership

- The keyboard forwards the resolved tempo on sequence selection or edit.
  Clearing the sequence restores 120 BPM. The existing 20–300 BPM range,
  four-beat meter and seconds-based event scheduling stay unchanged.
- StandaloneAudioEngine sets the initial graph tempo. On changes it visits
  the prepared processor caches on the message thread. Only Delay prepares
  new DSP state. Re-selecting the same tempo is constant time.
- DelayAudioProcessor keeps the shared CycleDsp::delayTimeSeconds mapping
  and CycleDelay processing used by Cycle 1. The message thread prepares
  a new delay, which starts with a fresh tail. It exchanges a slot with the
  audio thread using a lock-free index and ready bit. Each side owns one
  slot exclusively. The third holds either the latest publication or the
  returned state. Only the message thread releases buffers. Adoption costs
  one exchange at a block boundary and preserves held voices.
- The movie worker and scheduled offline captures pass tempo through the
  execution spec. No graph publication, MIDI retiming or preset migration
  is required to change tempo.

## Verification

Compare a short dry signal with its first repeat at 44.1 and 48 kHz.
Cover a tempo chosen before graph publication, multiple changes between
callbacks, held notes, same-tempo history, clearing a pattern and invalid BPM.
The movie worker test compares the same input at 120 and 240 BPM. At 48 kHz
the first 12,000 frames must match before the faster repeat begins.

A separate render of the Evolver Synpluck 2 excerpt measured the one-beat
repeat at 24,000 samples for 120 BPM and 20,571 samples for 140 BPM at 48 kHz.
