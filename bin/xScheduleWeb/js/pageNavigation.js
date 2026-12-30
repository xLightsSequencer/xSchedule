$(document).ready(function() {
  //populate current page
  updateCurrentPage(true);

});

window.addEventListener('popstate', function(event) {
  // the URL already shows the page to go back/forward to, so don't add another history entry
  updateCurrentPage(true);
})
var currentPage;

// Pages and plugins are loaded into this same document, so timers and status handlers they start would keep running
// after the user moves on. Pages start them with these helpers, and they are stopped when another page is shown.
var pageTimers = [];
var pageStatusHandlers = [];

// For asking xSchedule for news now and then. Not without a connection: the questions would only pile up.
function pageSetInterval(fn, ms) {
  var id = window.setInterval(function() {
    if (!connectionLost()) fn();
  }, ms);
  pageTimers.push(id);
  return id;
}

// fn is called with every playing status update while the page is shown
function pageOnStatus(fn) {
  pageStatusHandlers.push(fn);
}

// Answers can overtake each other. Wraps the handler of an answer, so that it is dropped when the same thing was asked
// again since, or when another page is shown.
var lastAsked = {};
var askedCount = 0;

function onlyLatest(what, fn) {
  var number = lastAsked[what] = ++askedCount;
  return function() {
    if (lastAsked[what] === number) fn.apply(this, arguments);
  };
}

function clearPageScope() {
  lastAsked = {};
  pageTimers.forEach(function(id) {
    window.clearInterval(id);
  });
  pageTimers = [];
  pageStatusHandlers = [];
}

function updateCurrentPage(fromHistory) {
  var currentPageArgs = getQueryVariable("args");
  if (currentPageArgs == false) {
    currentPageArgs = undefined;
  }
  if (getQueryVariable("page") != false) {
    updatePage('page', getQueryVariable("page"), currentPageArgs, fromHistory);
  } else if (getQueryVariable("plugin") != false) {
    updatePage('plugin', getQueryVariable("plugin"), currentPageArgs, fromHistory);
  } else {
    updatePage('page', 'home', undefined, fromHistory);
  }
}


// The address of a page or plugin, for links and the history
function pageUrl(type, pageName, args) {
  var url = 'index.html?' + type + '=' + encodeURIComponent(pageName);
  if (args != undefined && args !== "") {
    url += '&args=' + encodeURIComponent(args);
  }
  return url;
}

// For the onclick of a link to a page: the page is loaded here, unless the user asks for a new tab or window
function followPageLink(event, type, pageName, args) {
  if (event.ctrlKey || event.metaKey || event.shiftKey) {
    // Playlists also opens a menu, and Bootstrap's handler for that would cancel the new tab
    event.stopPropagation();
    return true;
  }
  updatePage(type, pageName, args);
  return false;
}

// A window that is open in the page (help, a night of the calendar) belongs to it. Without the fade, Bootstrap also
// takes its grey layer away at once, which would otherwise stay over the next page.
function closePageWindows() {
  $('#pageContent .modal').removeClass('fade').modal('hide');
}

// fromHistory: the URL already shows this page (first load, back/forward), so no new history entry is added
function updatePage(type, pageName, args, fromHistory) {
  //defocus nav
  $('#home').attr('class', "");
  $('#playlists').attr('class', "dropdown");
  $('#calendar').attr('class', "");
  $('#buttons').attr('class', "");
  $('#plugins').attr('class', "dropdown");
  $('#settings').attr('class', "");
  $('#tabBar a').each(function() {
    $(this).toggleClass('active', type == 'page' && $(this).attr('data-tab') == pageName);
  });
  currentPage = pageName;
  clearPageScope();
  closePageWindows();

  if (/Android|webOS|iPhone|iPad|iPod|BlackBerry/i.test(navigator.userAgent)) {
    $('#navbar').collapse('hide');
  }

  if (type == "page") {
    //populate new page
    $('#pageContent').load('pages/' + encodeURIComponent(pageName) + '.html', updateHelpButton);
    $('#' + $.escapeSelector(pageName)).attr('class', "active");
  } else if (type == "plugin") {
    var folder = encodeURIComponent(pageName);
    $('#pageContent').load('Plugins/' + folder + '/' + folder + '.html', updateHelpButton);
    $('#plugins').attr('class', "dropdown active");
  }
  if (!fromHistory) {
    window.history.pushState('page2', pageName, pageUrl(type, pageName, args));
  }
}

function getQueryVariable(variable) {
  var query = window.location.search.substring(1);
  var vars = query.split("&");
  for (var i = 0; i < vars.length; i++) {
    var pair = vars[i].split("=");
    if (pair[0] == variable) {
      return decodeURIComponent(pair[1]);
    }
  }
  return (false);
}
