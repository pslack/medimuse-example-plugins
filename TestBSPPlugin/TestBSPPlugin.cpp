#include "TestBSPPlugin.h"

#include <memory>

TestBSPPlugin::TestBSPPlugin() {
    if (platformAPI != nullptr) {
        initializedProcessors[medimuse::BioSignalType::ACC] = false;
        initializedProcessors[medimuse::BioSignalType::HR] = false;
        initializedProcessors[medimuse::BioSignalType::BVP] = false;
        initializedProcessors[medimuse::BioSignalType::EDA] = false;
        initializedProcessors[medimuse::BioSignalType::TEMP] = false;


        parameterPointers.reserve(4);

        // get a IParameter that we can use as a factory
        IParameter *factory = platformAPI->CREATE_PARAMETER_FACTORY(this, "Factory", "1.0.0");
        zeroCrossingParameter= std::shared_ptr<IParameter>(factory->create_param(this,"zero_crossing", false, false, "Detect zero crossings in the signal"));
        parameterPointers.push_back(zeroCrossingParameter.get());
        tippingPointParameter= std::shared_ptr<IParameter> (factory->create_param(this,"zero_crossing_1", false, false, "Detect zero crossing on first derivative"));
        parameterPointers.push_back(tippingPointParameter.get());
        onsetParameter = std::shared_ptr<IParameter>(factory->create_param(this,"onset", false, false, "Detect onsets in the signal"));
        parameterPointers.push_back(onsetParameter.get());
        muteProcessor = std::shared_ptr<IParameter>(factory->create_param(this,"mute_processor", false, false, "Mute the processor output"));
        parameterPointers.push_back(muteProcessor.get());
        //genreSelection = std::shared_ptr<IParameter>(factory->create_param(this,"genre_selection", 0, 0, 4, "Select a genre for the processor to use in its processing"));

        //use this to create params
        delete factory;
    }
}

TestBSPPlugin::~TestBSPPlugin() {
    DBG("TsetBSPPlugin::~TestBSPPlugin");
    parameterPointers.clear();
}

void TestBSPPlugin::onParameterChanged(const IParameter *parameter) {

}


void TestBSPPlugin::process_data_point(IInputSignal<float> *signal, IBioSignalProcessor<float> *processor,
                                       const float data[], int64_t timeStamp) {
    std::lock_guard<std::mutex> lock(processorMutex);

    if (timeStamp < lastTick) {
        DBG("Out of order data point received. Timestamp: " << timeStamp << " Last timestamp: " << lastTick);
        // we assume it is a seek event, let's clear all seq channels
        if (signal->get_biosignal_type() != medimuse::BioSignalType::HR) {
            for (ISequenceChannel * seq:processor->getSequenceChannels()) {
                 // this clears the past notes only if notes are empty
                // this allows any noteoffs to be processed
                seq->clearAllNotes();
            }
        }
    }

    lastTick = timeStamp;

    switch (processor->getBioSignalType()) {

        case medimuse::BioSignalType::HR:
            /// THE HR processor sets up a looping tranport, connects it to a new sequence channel
            /// and adds quarter notes to the sequence channel that are triggered by the heart rate tempo.
            /// This is a simple example of how to use the looping transport and sequence channel to create
            /// a rhythmic pattern based on the heart rate signal.  The tempo of the looping transport is set
            /// based on the heart rate data point and the transport is muted when the mute parameter is enabled.
            ///
            if (!initializedProcessors[medimuse::BioSignalType::HR]) {
                DBG("Initializing HR Processor signal " << signal << " processor " << processor);
                initializeDataWindows(signal);
                for (auto seq:processor->getSequenceChannels()) {
                    DBG("  HR Processor has sequence channel " << seq);
                    processor->remove_sequence_channel(seq);
                }
                new_looper_HR = processor->create_sequence_channel(0);
                new_looper_HR->setPrimal(true);
                new_looper_HR->setMidiMapped(true);
                new_looper_HR->setMidiChannel(9);

                DBG("  HR Processor created new sequence channel " << new_looper_HR);
                looping_transport_HR = processor->process_model()->create_looping_transport(processor->process_model()->get_timer_frequency());

                new_looper_HR->setTransport(looping_transport_HR);
                DBG("created loopint transport");


                /// add quarter noes to the looper
                new_looper_HR->addNote(0.0,NOTE(MidiController::midiKeyToHertz(GeneralMidiPercussion::BASS_DRUM_1),SIXTYFOURTH_NOTE,100));
                new_looper_HR->addNote(1.0,NOTE(MidiController::midiKeyToHertz(GeneralMidiPercussion::SNARE_DRUM_1),SIXTYFOURTH_NOTE,50));
                new_looper_HR->addNote(2.0,NOTE(MidiController::midiKeyToHertz(GeneralMidiPercussion::CLOSED_HI_HAT),SIXTYFOURTH_NOTE,100));
                new_looper_HR->addNote(3.0,NOTE(MidiController::midiKeyToHertz(GeneralMidiPercussion::CLAVES),SIXTYFOURTH_NOTE,50));
                looping_transport_HR->set_loop_length(4.0);
                looping_transport_HR->set_loop_start(0.0);
                looping_transport_HR->set_looping(true);
                looping_transport_HR->set_playing(!muteProcessor.get()->getBoolValue());
                initializedProcessors[medimuse::BioSignalType::HR] = true;
            }

            dataWindowProcessTick(signal,data);
            // if muted the looping transport stops playing
            looping_transport_HR->set_playing(!muteProcessor.get()->getBoolValue());
            looping_transport_HR->set_tempo(data[0]);  // set tempo based on heart rate
            // process heart rate data point
            break;
        case medimuse::BioSignalType::BVP: {
            ISequenceChannel *rhythmChannel = processor->getRhythmicSequenceChannel(0);
            ISequenceChannel *myMelodyChannel = processor->getMelodicSequenceChannel(0);
            if (!initializedProcessors[medimuse::BioSignalType::BVP]) {
                DBG("Initializing BVP Processor signal " << signal << " processor " << processor);
                initializeDataWindows(signal);
                rhythmChannel->setMidiMapped(true);
                rhythmChannel->setMidiChannel(9);

                // add an onset listener for each
                auto mySlider = dataWindows[{medimuse::BioSignalType::BVP,0}].get();
                if (mySlider != nullptr) {

                    mySlider->addOnsetListener([&](SlidingWindowCallbackFunctionInfo<float> msg) {
                        if (muteProcessor.get()->getBoolValue() || !onsetParameter.get()->getBoolValue()) {
                            return;
                        }
                        int omsg[] = {msg.msg};
                        processor->sendStateMessage("BVP_ONSET_SIGNAL", omsg, 1);
                        double ppq = rhythmChannel->getTransport()->get_ppq_position();
                        mySlider->setOnsetCooldownFromTempoandNotePPQ(rhythmChannel->getTransport()->get_tempo(),1.0);
                        double intensity = 0.5;
                        rhythmChannel->addNote(ppq, NOTE(MidiController::midiKeyToHertz(GeneralMidiPercussion::HIGH_TIMBALE), QUARTER_NOTE, intensity));
                    });

                    mySlider->addZeroCrossingListener([&](SlidingWindowCallbackFunctionInfo<float> msg) {
                        bool muted = muteProcessor ? muteProcessor->getBoolValue() : false;

                        if (muted || !zeroCrossingParameter.get()->getBoolValue()) return;

                        auto looper = rhythmChannel->getTransport();
                        double ppq = looper->get_ppq_position();
                        float slope = msg.derivative;

                        double note_frequency = MidiController::midiKeyToHertz(GeneralMidiPercussion::OPEN_HI_HAT);
                        if (slope < 0.0 ) {
                            note_frequency = MidiController::midiKeyToHertz(GeneralMidiPercussion::LOW_TIMBALE);
                        }

                        // convert the radians to an intensity value between 0 and 1
                        double intensity = 0.65f;

                        rhythmChannel->addNote(ppq, NOTE(note_frequency, SIXTYFOURTH_NOTE, intensity));
                    });
                    mySlider->addFirstDerivativeZeroCrossingListener([&](SlidingWindowCallbackFunctionInfo<float> msg) {

                    });
                }
                initializedProcessors[medimuse::BioSignalType::BVP] = true;
            }
            dataWindowProcessTick(signal,data);
            // process blood volume pulse data point
            break;
        }
        case medimuse::BioSignalType::ACC: {

            if (!initializedProcessors[medimuse::BioSignalType::ACC]) {
                DBG("Initializing ACC Processor signal " << signal << " processor " << processor);
                initializeDataWindows(signal);

                for (int i=0; i< signal->get_dimensionality();i++) {
                    auto window = dataWindows[{signal->get_biosignal_type(),i}];
                    if (window != nullptr) {
                        processor->getRhythmicSequenceChannel(i)->setMidiMapped(true);
                        processor->getRhythmicSequenceChannel(i)->setMidiChannel(9);
                        window->setFirstDerivativeThreshold(0.5);
                        window->setFirstDerivativeZeroCrossingCooldown(5);

                        window->addFirstDerivativeZeroCrossingListener([&,i](SlidingWindowCallbackFunctionInfo<float> msg) {
                            if (muteProcessor.get()->getBoolValue() || !tippingPointParameter.get()->getBoolValue()) {
                                return;
                            }
                            int omsg[] = {msg.msg};
                            processor->sendStateMessage(("ACC_ONSET_SIGNAL_DIM" + std::to_string(i)).c_str(), omsg, 1);
                            auto rhythmSeq = processor->getRhythmicSequenceChannel(i);
                            double ppq = rhythmSeq->getTransport()->get_ppq_position();
                            double intensity = std::abs(msg.currentValue / dataWindows[{signal->get_biosignal_type(),i}]->getMax() );
                              rhythmSeq->addNote(ppq,NOTE(MidiController::midiKeyToHertz(GeneralMidiPercussion::HIGH_AGOGO), SIXTYFOURTH_NOTE, intensity));
                        });
                    }
                }
                initializedProcessors[medimuse::BioSignalType::ACC] = true;
            }
            dataWindowProcessTick(signal,data);
            // process accelerometer data point
            break;
        }
        case medimuse::BioSignalType::EDA:
            if (!initializedProcessors[medimuse::BioSignalType::EDA]) {
                DBG("Initializing EDA Processor signal " << signal << " processor " << processor);
                initializeDataWindows(signal);
                initializedProcessors[medimuse::BioSignalType::EDA] = true;
            }
            dataWindowProcessTick(signal,data);
            // process electro-dermal activity data point
            break;
        case medimuse::BioSignalType::TEMP:
            // process temperature data point
            if (!initializedProcessors[medimuse::BioSignalType::TEMP]) {
                DBG("Initializing TEMP Processor signal " << signal << " processor " << processor);
                initializeDataWindows(signal);
                initializedProcessors[medimuse::BioSignalType::TEMP] = true;
            }
            dataWindowProcessTick(signal,data);
            break;
        default:
            break;
    }


}

void TestBSPPlugin::initializeDataWindows(FloatInputSignal signal) {
    for (int dimension = 0;dimension < signal->get_dimensionality();dimension++) {
        int windowSize = static_cast<int>(signal->get_frequency()); // default window size is 1 second of data
        int hopSize = windowSize / 2; // default hop size is 50% overlap
        if (signal->get_frequency()<4.0) {
            hopSize = windowSize;
        }
        dataWindows[{signal->get_biosignal_type(),dimension}] = std::make_shared<SlidingWindow<float>>(windowSize, hopSize );
    }
}

void TestBSPPlugin::dataWindowProcessTick(FloatInputSignal signal, const float data[]) {
        for (int dimension = 0;dimension < signal->get_dimensionality();dimension++) {
            auto window = dataWindows[{signal->get_biosignal_type(),dimension}];
            float val = data[dimension];
            window->addValue(val);
        }
}
