# Production sources compiled into xschedule_testlib.
#
# Keep this to what the tests need: add a file when a test starts using it (or when
# the linker asks for it). Paths are the same files the application builds.
set(XS_TEST_SOURCES
    # scheduling
    ${XS_SRC}/Schedule.cpp
    ${XS_SRC}/ScheduleDialog.cpp
    ${XS_SRC}/WindowGeometry.cpp
    ${XS_SRC}/City.cpp
    ${XS_SRC}/Holidays.cpp
    ${XS_SRC}/ScheduleCalendar.cpp

    # playlist branch step conditions
    ${XS_SRC}/PlayList/BranchCondition.cpp

    # what each command takes (built without the checks that need a running show)
    ${XS_SRC}/CommandManager.cpp

    # output processing (frame data manipulation)
    ${XS_SRC}/OutputProcess.cpp
    ${XS_SRC}/OutputProcessColourOrder.cpp
    ${XS_SRC}/OutputProcessDeadChannel.cpp
    ${XS_SRC}/OutputProcessDim.cpp
    ${XS_SRC}/OutputProcessDimWhite.cpp
    ${XS_SRC}/OutputProcessExcludeDim.cpp
    ${XS_SRC}/OutputProcessGamma.cpp
    ${XS_SRC}/OutputProcessRemap.cpp
    ${XS_SRC}/OutputProcessReverse.cpp
    ${XS_SRC}/OutputProcessSet.cpp
    ${XS_SRC}/OutputProcessSustain.cpp
    ${XS_SRC}/OutputProcessThreeToFour.cpp

    # the Local IP option
    ${XS_SRC}/LocalIPOverride.cpp

    # matrices built from xLights models (RGBEffects is provided by test_matrix_mapper.cpp)
    ${XS_SRC}/MatrixMapper.cpp
    ${XS_SRC}/ModelStartChannel.cpp

    # reading xLights' settings
    ${XS_SRC}/xScheduleConfig.cpp
    ${XS_SRC}/JsonConfig.cpp

    # show backups
    ${XS_SRC}/ShowBackups.cpp

    # crash reports without passwords
    ${XS_SRC}/ReportSecrets.cpp

    # network packet parsing
    ${XS_SRC}/OSCPacket.cpp

    # starting and stopping listeners (ListenerManager is stood in for by test_listener_stop.cpp)
    ${XS_SRC}/events/ListenerARTNet.cpp
    ${XS_SRC}/events/ListenerBase.cpp
    ${XS_SRC}/events/ListenerCSVFPP.cpp
    ${XS_SRC}/events/ListenerE131.cpp
    ${XS_SRC}/events/ListenerFPP.cpp
    ${XS_SRC}/events/ListenerMQTT.cpp
    ${XS_SRC}/events/ListenerOSC.cpp
    ${XS_SRC}/events/ListenerSerial.cpp

    # SMS plugin (xSMSDaemonApp::GetAction is provided by test_sms_plugin.cpp)
    ${XS_SRC}/xSMSDaemon/MagicWord.cpp
    ${XS_SRC}/xSMSDaemon/SMSDaemonOptions.cpp
    ${XS_SRC}/xSMSDaemon/SMSMessage.cpp

    # Remote Falcon plugin
    ${XS_SRC}/RemoteFalcon/RemoteFalconOptions.cpp

    # log diagnostics: thread names, command sources, watchdog
    ${XS_SRC}/Diagnostics.cpp

    # loading audio ahead of time (AudioManager is provided by test_audio_preload.cpp)
    ${XS_SRC}/PlayList/AudioPreload.cpp

    # blending / misc
    ${XS_SRC}/Blend.cpp
    ${XS_SRC}/md5.cpp

    # web server
    ${XS_SRC}/wxHTTPServer/connection.cpp
    ${XS_SRC}/wxHTTPServer/context.cpp
    ${XS_SRC}/wxHTTPServer/message.cpp
    ${XS_SRC}/wxHTTPServer/pages.cpp
    ${XS_SRC}/wxHTTPServer/pathutil.cpp
    ${XS_SRC}/wxHTTPServer/request.cpp
    ${XS_SRC}/wxHTTPServer/response.cpp
    ${XS_SRC}/wxHTTPServer/server.cpp
    ${XS_SRC}/wxHTTPServer/sha1.cpp
    ${XS_SRC}/wxHTTPServer/status.cpp

    # xSchedule's no-op Discovery (referenced by some output classes)
    ${XS_SRC}/DiscoveryStub.cpp

    # xLights core: the outputs layer (OutputManager decodes start channels)
    ${XL_ROOT}/src-core/outputs/ArtNetOutput.cpp
    ${XL_ROOT}/src-core/outputs/Controller.cpp
    ${XL_ROOT}/src-core/outputs/ControllerEthernet.cpp
    ${XL_ROOT}/src-core/outputs/ControllerNull.cpp
    ${XL_ROOT}/src-core/outputs/ControllerSerial.cpp
    ${XL_ROOT}/src-core/outputs/DDPOutput.cpp
    ${XL_ROOT}/src-core/outputs/DMXOutput.cpp
    ${XL_ROOT}/src-core/outputs/E131Output.cpp
    ${XL_ROOT}/src-core/outputs/GenericSerialOutput.cpp
    ${XL_ROOT}/src-core/outputs/IPOutput.cpp
    ${XL_ROOT}/src-core/outputs/KinetOutput.cpp
    ${XL_ROOT}/src-core/outputs/LorController.cpp
    ${XL_ROOT}/src-core/outputs/LorControllers.cpp
    ${XL_ROOT}/src-core/outputs/LOROptimisedOutput.cpp
    ${XL_ROOT}/src-core/outputs/LOROutput.cpp
    ${XL_ROOT}/src-core/outputs/NullOutput.cpp
    ${XL_ROOT}/src-core/outputs/OPCOutput.cpp
    ${XL_ROOT}/src-core/outputs/OpenDMXOutput.cpp
    ${XL_ROOT}/src-core/outputs/OpenPixelNetOutput.cpp
    ${XL_ROOT}/src-core/outputs/Output.cpp
    ${XL_ROOT}/src-core/outputs/OutputManager.cpp
    ${XL_ROOT}/src-core/outputs/PixelNetOutput.cpp
    ${XL_ROOT}/src-core/outputs/RenardOutput.cpp
    ${XL_ROOT}/src-core/outputs/serial.cpp
    ${XL_ROOT}/src-core/outputs/SerialOutput.cpp
    ${XL_ROOT}/src-core/outputs/TestPreset.cpp
    ${XL_ROOT}/src-core/outputs/TwinklyOutput.cpp
    ${XL_ROOT}/src-core/outputs/xxxEthernetOutput.cpp
    ${XL_ROOT}/src-core/outputs/xxxSerialOutput.cpp
    ${XL_ROOT}/src-core/outputs/ZCPPOutput.cpp
    ${XL_ROOT}/src-core/controllers/BaseController.cpp
    ${XL_ROOT}/src-core/controllers/ControllerCaps.cpp
    ${XL_ROOT}/src-core/controllers/Falcon.cpp
    ${XL_ROOT}/src-core/models/Pixels.cpp
    ${XL_ROOT}/src-core/utils/AppCallbacks.cpp
    ${XL_ROOT}/src-core/utils/CurlManager.cpp
    ${XL_ROOT}/src-core/utils/FileUtils.cpp
    ${XL_ROOT}/src-core/utils/LayoutLock.cpp
    ${XL_ROOT}/src-core/utils/ip_utils.cpp
    ${XL_ROOT}/src-core/utils/Parallel.cpp
    ${XL_ROOT}/src-core/utils/RangeWorkPool.cpp
    ${XL_ROOT}/src-core/utils/xlExceptionDescribe.cpp
    ${XL_ROOT}/src-core/utils/JobPool.cpp
    ${XL_ROOT}/src-core/utils/LayoutObjectId.cpp
    ${XL_ROOT}/src-core/utils/LayoutRenameLog.cpp
    ${XL_ROOT}/src-core/utils/ShowFileGuard.cpp
    ${XL_ROOT}/src-core/utils/SpecialOptions.cpp
    ${XL_ROOT}/src-core/utils/string_utils.cpp
    ${XL_ROOT}/src-core/utils/TraceLog.cpp
    ${XL_ROOT}/src-core/utils/UtilFunctions.cpp
    ${XL_ROOT}/src-ui-wx/shared/utils/wxUtilities.cpp
    ${XS_REPO_ROOT}/dependencies/pugixml/src/pugixml.cpp
)
