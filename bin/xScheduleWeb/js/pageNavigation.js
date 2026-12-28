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

function pageSetInterval(fn, ms) {
  var id = window.setInterval(fn, ms);
  pageTimers.push(id);
  return id;
}

// fn is called with every playing status update while the page is shown
function pageOnStatus(fn) {
  pageStatusHandlers.push(fn);
}

function clearPageScope() {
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

  if (/Android|webOS|iPhone|iPad|iPod|BlackBerry/i.test(navigator.userAgent)) {
    $('#navbar').collapse('hide');
  }

  var url;
  if (type == "page") {
    //populate new page
    $('#pageContent').load('pages/' + encodeURIComponent(pageName) + '.html');
    $('#' + $.escapeSelector(pageName)).attr('class', "active");
    url = 'index.html?page=' + encodeURIComponent(pageName);
  } else if (type == "plugin") {
    var folder = encodeURIComponent(pageName);
    $('#pageContent').load('Plugins/' + folder + '/' + folder + '.html');
    $('#plugins').attr('class', "dropdown active");
    url = 'index.html?plugin=' + folder;
  }
  if (args != undefined && args !== "") {
    url += '&args=' + encodeURIComponent(args);
  }
  if (!fromHistory && url) {
    window.history.pushState('page2', pageName, url);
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
