(function () { 'use strict';

// -----------------------------------------------------------------
// Helper: perform a GET request and return a Promise that resolves
// to the raw text payload.
// -----------------------------------------------------------------
function ajaxGetText(url) {
  return new Promise(function (resolve, reject) {
    var xhr = new XMLHttpRequest();
    xhr.open('GET', url, true);
    xhr.responseType = 'text'; // ask for plain text
    xhr.onload = function () {
      if (xhr.status >= 200 && xhr.status < 300) {
        // Some browsers may still give us a string even if we set
        // responseType, so we just pass it through.
        resolve(xhr.responseText);
      }
      else {
        reject(new Error('GET ' + url + ' failed with status ' + xhr.status));
      }
    };
    xhr.onerror = function () {
      reject(new Error('Network error while GET ' + url));
    };
    xhr.send();
  });
}

document.addEventListener('click', function (e) {
    if (!e.target.matches('.delBtn')) return;   // ignore unrelated clicks

    var filename = e.target.dataset.name;
    if (!filename) return;

    // Build the DELETE request URL – you can also use a body if you prefer
    var url = 'uploads/delete?file=' + encodeURIComponent(filename);

    fetch(url, {
        method: 'DELETE',
        credentials: 'same-origin'   // send cookies if you use sessions
    })
    .then(function (resp) {
        if (!resp.ok) throw new Error('Server responded ' + resp.status);
        // Remove the row from the UI
        var row = e.target.closest('tr');
        if (row) row.parentNode.removeChild(row);
    })
    .catch(function (err) {
        console.error('Delete failed:', err);
        alert('Could not delete the file.');
    });
});

// -----------------------------------------------------------------
// Helper: create a single <tr> element for one image entry.
// -----------------------------------------------------------------
function makeRow(entry) {
  // entry = { name: "cat.jpg", url: "/uploads/cat.jpg" }
  var tr = document.createElement('tr');
  // preview column
  var tdImg = document.createElement('td');
  var img = document.createElement('img');
  img.src = entry.url; // browser will request the file
  img.alt = entry.name;
  img.style.maxHeight = '120px'; // keep thumbnails tidy
  tdImg.appendChild(img);
  tr.appendChild(tdImg);
  // filename column
  var tdName = document.createElement('td');
  tdName.textContent = entry.name;
  tr.appendChild(tdName);
  // delete button column
  var tdDel = document.createElement('td');
  var btn = document.createElement('button');
  btn.textContent = 'Delete';
  btn.className = 'delBtn';
  btn.dataset.name = entry.name; // store filename
  tdDel.appendChild(btn);
  tr.appendChild(tdDel);
  // hidden field with the filename
  var hidden = document.createElement('input');
  hidden.type = 'hidden';
  hidden.name = 'file';
  hidden.value = entry.name;
  return tr;
}

// -----------------------------------------------------------------
// Convert the raw index.txt contents into an array of entry objects.
// Supports both "name|url" and "name" formats.
// -----------------------------------------------------------------
function parseIndex(txt) {
    var entries = [];

    // Split on newlines – handles both LF and CRLF.
    var lines = txt.split(/\r?\n/);
    for (var i = 0; i < lines.length; ++i) {
        var line = lines[i].trim();
        if (!line) continue;                 // skip blank lines

        var parts = line.split('|');          // pipe separates name & url
        var name = parts[0];
        var url  = (parts.length > 1) ? parts[1] : ('file/storage/' + name);

        entries.push({ name: name, url: url });
    }
    return entries;
}

    // -----------------------------------------------------------------
    // Main routine – called once the DOM is ready.
    // -----------------------------------------------------------------
function populateGallery() {
    var tbody = document.getElementById('gallery-body');
    if (!tbody) {
        console.warn('gallery.js: <tbody id="gallery-body"> not found – aborting.');
        return;
    }

    // Show a temporary “loading…” row while we wait for the server.
    var loadingTr = document.createElement('tr');
    var loadingTd = document.createElement('td');
    loadingTd.colSpan = 3;
    loadingTd.textContent = 'Loading…';
    loadingTd.style.fontStyle = 'italic';
    loadingTr.appendChild(loadingTd);
    tbody.appendChild(loadingTr);

    // NEW: fetch the plain‑text index file
    ajaxGetText('file/storage/index.txt')
        .then(function (rawTxt) {
            // Parse the text into an array of {name,url} objects
            var list = parseIndex(rawTxt);

            // Clear the “loading” row (and any previous rows)
            while (tbody.firstChild) {
                tbody.removeChild(tbody.firstChild);
            }

            if (list.length === 0) {
                var emptyTr = document.createElement('tr');
                var emptyTd = document.createElement('td');
                emptyTd.colSpan = 3;
                emptyTd.textContent = 'No images uploaded yet.';
                emptyTd.style.fontStyle = 'italic';
                emptyTr.appendChild(emptyTd);
                tbody.appendChild(emptyTr);
                return;
            }

            // Append a row for each image
            for (var i = 0; i < list.length; ++i) {
                var row = makeRow(list[i]);
                tbody.appendChild(row);
            }
        })
        .catch(function (err) {
            console.error('gallery.js – failed to load index.txt:', err);
            // Keep the loading row but change its text to indicate error
            loadingTd.textContent = 'Gallery is empty';
            loadingTd.style.color = 'red';
        });
}
        // -----------------------------------------------------------------
    // Wait for the document to be ready (compatible with old browsers)
    // -----------------------------------------------------------------
    if (document.readyState === 'loading') {
        document.addEventListener('DOMContentLoaded', populateGallery);
    } else {
        // Document already parsed
        populateGallery();
    }
})();
