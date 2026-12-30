var ipAddress = "";
window.onload = function() {
  checkLogInStatus();
  window.setInterval(function() { checkLogInStatus(); }, 5000);
}

// onReady is called when a password can be sent
function checkLogInStatus(onReady) {
  $.ajax({
    url: '/xScheduleQuery?Query=GetPlayingStatus',
    dataType: "json",
    success: function(response) {
      if (response.result != "not logged in") {
        window.location.href = "index.html";
        console.log("logged in");
      } else if (response.result == "not logged in") {
        ipAddress = response.ip;
        if (onReady) onReady();
      }
    },
    error: function() {
      if (onReady) $("#error").text("No answer from xSchedule. Try again.");
    }
  });
}

function loginSubmit() {
  if (ipAddress == "") {
    // the password is sent as a hash with this address, which the first answer brings
    checkLogInStatus(loginSend);
  } else {
    loginSend();
  }
}

function loginSend() {
  var password = $("#webPassword")[0].value;
  var hash = MD5(ipAddress + password);
  $.ajax({
    url: '/xScheduleLogin?Credential=' + hash,
    dataType: "json",
    success: function(response) {
      console.log(response);
      if (response.result == "failed") {
        $("#error").html($("<h5>").text(response.message));
        $("#webPassword")[0].value = "";
      } else if (response.result == "ok") {
        var message = "<h5>Logging In</h5>";
        $("#error").html(message);
        window.location.href = 'login.html';
      }
    },
    error: function(error) {
      $("#error").text("ERROR: " + error.statusText);
    }
  });
}

function forgotPassword() {
  window.alert("Reset Password: Change password in | Tools - Options | in GUI");
}
