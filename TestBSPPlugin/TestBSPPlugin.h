
    
#pragma once

#include "libMapleMuse.h"
#include "BasePluginImplementation.h"
#include <vector>
#include <memory>
#include "SlidingWindow.h"


static const PLUGIN_PLATFORM_API *platformAPI = nullptr;

struct BioDimensionIndex {
    medimuse::BioSignalType signalType;
    int dimensionIndex;
    bool operator < (const BioDimensionIndex &other) const {
        if (signalType < other.signalType) {
            return true;
        } else if (signalType == other.signalType) {
            return dimensionIndex < other.dimensionIndex;
        } else {
            return false;
        }
    }

};

class MAPLEMUSE_API TestBSPPlugin : public BasePluginImplementation, IBioSignalProcessorCallback<float>{
public:
    TestBSPPlugin();
    ~TestBSPPlugin() override;

    /// No copy constructor available
    NOT_COPYABLE(TestBSPPlugin)
    /// No assignment copy available
    NOT_ASSIGNABLE(TestBSPPlugin)
    static MediMusePluginDetails plugeets;
    void onParameterChanged(const IParameter *parameter) override ;

    // if options change in an option list type parameter this will be fired off
    void onListOptionValuesChanged(const IParameter *parameter) override{}

    // The system will call start when starting your plugin
    void start() override {DBG(getPluginDetails().className << " -  start");}
    // The system may call stop to give you a chance for cleanup
    void stop() override {DBG(getPluginDetails().className << " - stop");}
    // The system may call reset, take the opportunity to reset the state of your plugin
    void reset() override {DBG(getPluginDetails().className << " - reset");}

    const char *get_name() override {return plugeets.pluginName;}
    const char *get_group() override {return plugeets.pluginGroup;}
    // define a static for plugin details, you don;t have to do it this way but
    // plugin details must be passed in
    static MediMusePluginDetails getPluginDetails();

    // this is the very important part of your signal processor
    // the system will call this with a data tick that you use in your signal processor stream
    void process_data_point(IInputSignal<float> *signal,
                            IBioSignalProcessor<float> *processor,
                            const float data[], int64_t timeStamp) override ;

    // when you subscribe to messages (set up subscriptions in plugin description)
    // messages will arrive here
    void process_state_message(IStateMessage *msg) override {DBG(getPluginDetails().className << " - process_state_message");};
    // the system some times needs a pointer to the instance of your plugin
    // return it here.  you are actually managing lists of instances in PLUGIN_IMPLEMENTATION below
    IBioSignalProcessorCallback<float> * get_processor_pointer() override {return this;}

    // a base implementation is provided here you do not have to do it this way but it works
    [[nodiscard]] MediMusePluginDetails get_plugin_details() const override {return plugeets;}

    // parameters
    // return the number of parameter this plugin provides
    // this generated plugin shows you haw to provide 1 parameter
    unsigned long get_number_of_parameters() override {return parameterPointers.size();}
    // provide the caller (MediMuse system) with the parameter pointer
    // you are responsible for the memory management and a good way is provided in this example
    IParameter *get_parameter(unsigned long index) override {return parameterPointers[index];}

    void addPluginNotificationListener(IPluginNotificationListener* listener) override {}
    void removePluginNotificationListener(IPluginNotificationListener* listener) override {}

    IPlugin *get_plugin_instance() override {return this;}
    /// Get the parameters in the channel
    /// @return a vector of parameters
    [[nodiscard]] std::vector<IParameter *> get_plugin_parameters() const override {return parameterPointers;}

    const char *get_maple_uuid() override {return TestBSPPlugin::plugeets.uuid;}
    void set_maple_uuid(const char * newUuid) override{}

  private:
    std::vector<IPluginNotificationListener *> listeners;
    /// when the plugin instances we can get a pointer to a parameter factory
    std::vector<IParameter *> parameterPointers;
    std::map<medimuse::BioSignalType, bool> initializedProcessors;
    std::mutex processorMutex;
    std::map<BioDimensionIndex,std::shared_ptr<SlidingWindow<float>>> dataWindows;
    ILoopingTransport *looping_transport_HR;
    ISequenceChannel *new_looper_HR;
    int64_t lastTick;

    void initializeDataWindows(FloatInputSignal signal);
    void dataWindowProcessTick(FloatInputSignal signal, const float data[]);
    std::shared_ptr<IParameter> zeroCrossingParameter;
    std::shared_ptr<IParameter> tippingPointParameter;
    std::shared_ptr<IParameter> onsetParameter;
    std::shared_ptr<IParameter> muteProcessor;


};

/// our plugin must have a get details function defined as static
MediMusePluginDetails TestBSPPlugin::plugeets;

inline MediMusePluginDetails TestBSPPlugin::getPluginDetails() {

    plugeets.apiVersion = MEDIMUSE_PLUGIN_API_VERSION;
    plugeets.className  =  "TestBSPPlugin";
    plugeets.pluginName =  "TestBSPPlugin";
    plugeets.pluginGroup = "test-1"; // put a unique group id if you have multiple plugins
    plugeets.pluginVersion = "1.0.0";
    plugeets.pluginAuthor =  "Peter Slack";
    plugeets.pluginDescription = "A Test Plugin";
    plugeets.majorVersion =  1;
    plugeets.minorVersion =  0;
    plugeets.pluginType = PluginType::BIOSIGNAL_PROCESSOR;
    plugeets.bioSignalType =  medimuse::BioSignalType::FREE; // type free can be used with any signal, select more specific if it is specialized
    plugeets.uuid = "352abe09-2836-456b-8907-880b51db56c6";
    return plugeets;

}
//This is the glue that makes things work and is absolutely required
//your project name is prepended to underlying interface marshalling
//your methods are witred in using these names during the plugin registration
PLUGIN_IMPLEMENTATION(TestBSPPlugin);

extern "C" MAPLEMUSE_API void initialize_plugin_platform(const PLUGIN_PLATFORM_API *api, void *handle) {
    TestBSPPlugin::plugeets.libraryHandle = handle;
    api->PLATFORM_REGISTER_PLUGIN("TestBSPPlugin",handle);
// you can register multiple plugins here's how
//    AnotherTestBSPPlugin::plugeets.libraryHandle = handle;
//    api->PLATFORM_REGISTER_PLUGIN("AnotherTestBSPPlugin",handle);
    platformAPI = api;  // we do this so we can access platform features from the plugin
}

