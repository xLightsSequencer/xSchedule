$(document).ready(function() {
  loadSettings();
  populateSideBar();


        $('#webColorSetting').colorpicker();

  $("#toggleMuteSetting").change(function() {
    if ($("#toggleMuteSetting").prop("checked") == true)
      $("#smartVolumeSetting").prop("checked", false);
  });
  $("#smartVolumeSetting").change(function() {
    if ($("#smartVolumeSetting").prop("checked") == true)
      $("#toggleMuteSetting").prop("checked", false);
  });
});

//if enter in one of the settings fields (bound to this page's fields, not the document, so it stops when the page is left)
$('#mainContainer').on('keypress', 'input, select', function(e) {
  if (e.which == 13) {
    updateSettings();
  }
})

function loadSettings() {
  if (uiSettings != undefined) {
    $('#webNameSetting').val(uiSettings.webName);
    $('#webColorSetting').val(uiSettings.webColor);
    $('#notificationLevelSetting').val(uiSettings.notificationLevel);
    //nav buttons
    $("#smartVolumeSetting").prop("checked", uiSettings.navbuttons[0].volumeMute);
    $("#smartBrightnessSetting").prop("checked", uiSettings.navbuttons[0].brightnessLevel);
    $("#outputToLightsSetting").prop("checked", uiSettings.navbuttons[0].outputtolights);
    $("#repeatPlaylistSetting").prop("checked", uiSettings.navbuttons[0].playlistlooping);
    $("#repeatStepsSetting").prop("checked", uiSettings.navbuttons[0].steplooping);
    $("#toggleRandomSetting").prop("checked", uiSettings.navbuttons[0].random);
    $("#toggleMuteSetting").prop("checked", uiSettings.navbuttons[0].toggleMute);

  } else {
    // the settings are still loading
    setTimeout(loadSettings, 100);
  }
}


function updateSettings() {
  window.scrollTo(0, 0);
  var updatedSettings = {
    "webName": $('#webNameSetting').val(),
    "webColor": $('#webColorSetting').val(),
    "notificationLevel": $('#notificationLevelSetting').val(),
    // this page has no controls for these, so keep what is stored
    "pages": uiSettings.pages,
    "navbuttons": [{
      "random": $("#toggleRandomSetting").prop("checked"),
      "steplooping": $("#repeatStepsSetting").prop("checked"),
      "playlistlooping": $("#repeatPlaylistSetting").prop("checked"),
      "volumeMute": $("#smartVolumeSetting").prop("checked"),
      "brightnessLevel": $("#smartBrightnessSetting").prop("checked"),
      "outputtolights": $("#outputToLightsSetting").prop("checked"),
      "toggleMute": $("#toggleMuteSetting").prop("checked")
    }]
  };
  //Save settings, Update UI
  storeKey('uiSettings', JSON.stringify(updatedSettings), '', function() {
    uiSettings = updatedSettings;
    populateUI();
  });
}

function resetSettings() {
  if (window.confirm('Reset the web settings to the defaults? The name, the color and the buttons change on every phone and computer, and this cannot be undone.')) {
    loadUISettings(true);
  }
}
