function pageBusy(busy){
    if (busy === true){
        // Disable the body
        document.body.style.pointerEvents = 'none';
        document.body.style.opacity = '0.5'; // Dim the screen
        // Create a loading cell
        const loadingCell = document.createElement('div');
        loadingCell.className = "spinner"; // Add a class for styling

        // Insert the loading cell into the usage section
        const usageSection = document.querySelector('.usage-section'); // Adjust as needed
        usageSection.appendChild(loadingCell);
        // Hide the usage bar
        const usageBarInternal = document.getElementById('usageBarInternal');
        if (usageBarInternal) {
            usageBarInternal.style.display = 'none'; // Hide the usage bar
        }
        const usageTextInternal = document.getElementById('usageTextInternal');
        if (usageTextInternal) {
            usageTextInternal.style.display = 'none'; // Hide the usage bar
        }
        if (SD){
            const usageBarSD = document.getElementById('usageBarSD');
            if (usageBarSD) {
                usageBarSD.style.display = 'none'; // Hide the usage bar
            }
            const usageTextSD = document.getElementById('usageTextSD');
            if (usageTextSD) {
                usageTextSD.style.display = 'none'; // Hide the usage bar
            }
        }
    } else {
        document.body.style.pointerEvents = 'auto';
        document.body.style.opacity = '1'; // Restore opacity
        
        // Remove the loading cell from the usage section
        const spinnerCells = document.querySelectorAll('.spinner');
        spinnerCells.forEach(cell => cell.remove()); // Remove all loading cells
        
        const loadingCells = document.querySelectorAll('.initialLoading');
        loadingCells.forEach(cell => cell.remove()); // Remove all loading cells
        
        // Restore the usage bar and text
        const usageBarInternal = document.getElementById('usageBarInternal');
        if (usageBarInternal) {
            usageBarInternal.style.display = 'block'; // Show the usage bar again
        }
        
        const usageTextInternal = document.getElementById('usageTextInternal');
        if (usageTextInternal) {
            usageTextInternal.style.display = 'block'; // Show the usage text again
        }

        if (SD){
            const usageBarSD = document.getElementById('usageBarSD');
            if (usageBarSD) {
                usageBarSD.style.display = 'block'; // Show the usage bar again
            }
            
            const usageTextSD = document.getElementById('usageTextSD');
            if (usageTextSD) {
                usageTextSD.style.display = 'block'; // Show the usage text again
            }
        }
    }
}

function uploadingBusy(busy){
    const uploadSection = document.querySelectorAll('#uploadSection');
    
    uploadSection.forEach(uploadSection => {
        uploadSection.style.display = busy ? 'none' : 'block'; // Toggle display based on busy state
    });
}

function updateTable(fileDataArray, selectedFile) {
    const fileListInternal = document.getElementById('fileListInternal'); // Get tbody element of the file table
    const fileListSD = document.getElementById('fileListSD');
    // Clear the current table content
    fileListInternal.innerHTML = "";
    fileListSD.innerHTML = "";

    let selectedRowParent = null;

    // Loop through the provided file data array to populate the table
    fileDataArray.forEach(fileData => {
        addFileToTable(
            fileData.fileName,  // File name
            fileData.hexSize,   // .hex size
            fileData.eepSize,   // .eep size
            fileData.chipName,  // Chip name
            fileData.SD         // is in SD card
        );

        // Store the correct tbody for highlighting later
        if (fileData.fileName === selectedFile) {
            selectedRowParent = fileData.SD ? fileListSD : fileListInternal;
        }
    });

    // Highlight the selected row
    if (selectedRowParent) {
        // Trigger click on the correct tab link
        if (selectedRowParent.id === 'fileListSD') {
            document.querySelector('nav a[onclick*="sd-card"]').click();
        } else {
            document.querySelector('nav a[onclick*="internal-storage"]').click();
        }
        const rows = selectedRowParent.querySelectorAll('tr');
        rows.forEach(row => {
            const nameCell = row.querySelector('td');
            if (nameCell && nameCell.textContent === selectedFile) {
                selectFile(row);
            }
        });
    }
}

function removePendingRow(sdCard) {
    // Choose the target table based on sdCard flag
    const targetTable = sdCard 
        ? document.getElementById("fileListSD") 
        : document.getElementById("fileListInternal");

    // Get all rows in the target table
    const rows = targetTable.querySelectorAll('tr');

    // Remove the last row if any rows exist
    if (rows.length > 0) {
        targetTable.removeChild(rows[rows.length - 1]);
    }
}

function addFileToTable(fileName, hexValue, eepValue, chipName, sdCard) {
    // Choose table body based on sdCard flag
    const fileList = sdCard
        ? document.getElementById('fileListSD')
        : document.getElementById('fileListInternal');

    // Create a new row and cells
    const newRow = document.createElement('tr');
    newRow.onclick = function() { sendSelectFile(this); };

    const nameCell = document.createElement('td');
    nameCell.textContent = fileName;
    newRow.appendChild(nameCell);

    if (hexValue === null){
        const loadingCell = document.createElement('td');
        loadingCell.innerHTML = '<div class="spinner"></div>'; // Add spinner div
        newRow.appendChild(loadingCell);
    } else {
        const hexCell = document.createElement('td');
        hexCell.textContent = formatBytes(hexValue) + " Bytes"; 
        newRow.appendChild(hexCell);
    }

    if (eepValue === null){
        const loadingCell = document.createElement('td');
        loadingCell.innerHTML = '<div class="spinner"></div>'; // Add spinner div
        newRow.appendChild(loadingCell);
    } else {
        const eepCell = document.createElement('td');
        eepCell.textContent = formatBytes(eepValue) + " Bytes";
        newRow.appendChild(eepCell);
    }

    if (chipName === null){
        const loadingCell = document.createElement('td');
        loadingCell.innerHTML = '<div class="spinner"></div>'; // Add spinner div
        newRow.appendChild(loadingCell);
    } else {
        const chipCell = document.createElement('td');
        chipCell.textContent = chipName;
        newRow.appendChild(chipCell);
    }

    const deleteCell = document.createElement('td');
    deleteCell.className = "delete-icon";
    deleteCell.innerHTML = "🗑️";
    deleteCell.onclick = function(event) { deleteFile(event, fileName, sdCard); };
    newRow.appendChild(deleteCell);

    // Append the new row to the appropriate file list table body
    fileList.appendChild(newRow);
}

function openTab(tabName, element) {
    // Deactivate all tabs
    const tabs = document.querySelectorAll('nav a');
    tabs.forEach(tab => tab.classList.remove('active'));

    // Always activate the clicked tab
    element.classList.add('active');

    // Hide all tab content
    const tabContents = document.querySelectorAll('.tab-content');
    tabContents.forEach(content => content.classList.remove('active-content'));

    // Special case: SD card tab with no SD inserted
    if (tabName === 'sd-card' && SD === false) {        
        showAlert('Failed to fetch data from SD card', 'No SD card detected'); 
        return; // Do not activate tab content
    }

    // Normal case: show the tab content
    document.getElementById(tabName).classList.add('active-content');
}


function selectFile(row){
    const rowsInternal = document.querySelectorAll('#fileListInternal tr');
    rowsInternal.forEach(r => r.classList.remove('selected'));
    const rowsSD = document.querySelectorAll('#fileListSD tr');
    rowsSD.forEach(r => r.classList.remove('selected'));
    row.classList.add('selected');
}

function fetchInitialData() {
    // Show loading indication
    pageBusy(true);
    uploadingBusy(true);
    const xhr = new XMLHttpRequest();
    xhr.open('GET', '/initialData', true);
    xhr.setRequestHeader('Content-Type', 'application/json');

    xhr.onload = function() {
        if (xhr.status === 200) {
            // Parse the response JSON
            const response = JSON.parse(xhr.responseText);
            document.getElementById('engineerToggle').checked = response.engineerMode; // Engineer mode status
            document.getElementById('HVToggle').checked = response.HVMode; // HV mode status
            document.getElementById('LEDBrightnessSlider').value = response.led_brightness;    // LED brightness
            document.getElementById('LEDBrightnessSliderValue').innerHTML = response.led_brightness + "%";    // LED brightness
            document.getElementById('ScreenBrightnessSlider').value = response.screen_brightness;    // Screen brightness
            document.getElementById('ScreenBrightnessSliderValue').innerHTML = response.screen_brightness + "%";    // Screen brightness
            document.getElementById('SleepTimerSlider').value = response.sleep_timer;    // Sleep Timer
            document.getElementById('SleepTimerSliderValue').innerHTML = response.sleep_timer + "m";    // Sleep Timer
            currentLEDBrightness = response.led_brightness;
            currentScreenBrightness = response.screen_brightness;
            currentSleepTimer = response.sleep_timer;
            currentDeviceName = response.name;
            setDeviceName(response.name);
            updateUsageBarInternal(response.usedInternal, response.totalInternal); // Update with used and total bytes
            SD = response.SD;
            if (SD){
                updateUsageBarSD(response.usedSD, response.totalSD);
            }
            updateTable(response.firmwareArray, response.selectedFirmware);
            updateFirmwareVersion("Current Firmware Version: " + response.fwVersion);
            // You can now update your UI or perform further actions based on the data
        } else if (xhr.status === 400) {
            try {
                showAlert('Failed to fetch initial data', response.error);  // Log the error message
            } catch (e) {
                // Do nothing on error
            }
        } else {
            showAlert('Failed to fetch initial data', 'Unknown Error');
        }
        pageBusy(false); // Reset the page state
        uploadingBusy(false);
    };

    xhr.onerror = function() {
        showAlert('Failed to fetch initial data', 'No WiFi connection!<br>Ensure your device is on WiFi mode and connected');
        pageBusy(false); // Reset the page state
        uploadingBusy(false);
    };

    xhr.send();
}

function sendSelectFile(row) {
    pageBusy(true);
    // Get the selected file name from the row
    const selectedFileName = row.querySelector('td').innerText; // Assuming the file name is in the first <td> of the row

    const xhr = new XMLHttpRequest();
    xhr.open('POST', '/selectFile', true);
    xhr.setRequestHeader('Content-Type', 'application/x-www-form-urlencoded');
    xhr.onload = function() {
        if (xhr.status === 200) {
            // Update the selected file
            selectFile(row);
        } else if (xhr.status === 400) {
            try {
                showAlert('Failed to select the file', response.error);  // Log the error message
            } catch (e) {
                // Do nothing on error
            }
        } else {
            showAlert('Failed to select the file', 'Unknown Error');
        }
        pageBusy(false); // Reset the page state
    };

    xhr.onerror = function() {
        showAlert('Failed to select the file', 'No WiFi connection!<br>Ensure your device is on WiFi mode and connected');
        pageBusy(false); // Reset the page state
    };

    // Send the selected file name in the request body as JSON
    xhr.send(JSON.stringify({ 
        sel: selectedFileName  // Use the selected file name from the row
    }));
}

function deleteFile(event, fileName, sdCard) {
    event.stopPropagation();
    
    const row = event.target.closest('tr');
    if (row) {
        const fileListInternal = document.getElementById('fileListInternal');
        const fileListSD = document.getElementById('fileListSD');
        const targetTable = sdCard ? fileListSD : fileListInternal;
        const otherTable = sdCard ? fileListInternal : fileListSD;

        const rows = targetTable.querySelectorAll('tr');
        const rowIndex = Array.from(rows).indexOf(row);
        const selectedRow = targetTable.querySelector('.selected');
        const isSelectedRow = selectedRow === row;
        let selectedFileName = "";

        row.remove();

        // Auto-select nearest file
        const remainingRows = targetTable.querySelectorAll('tr');
        if (isSelectedRow) {
            if (remainingRows.length > 0) {
                const nearestRow = rowIndex > 0 ? remainingRows[rowIndex - 1] : remainingRows[0];
                selectFile(nearestRow, sdCard);
                selectedFileName = nearestRow.querySelector('td').innerText;
            } else {
                const otherRows = otherTable.querySelectorAll('tr');
                if (otherRows.length > 0) {
                    const fallbackRow = otherRows[0];
                    const fallbackSD = otherTable === fileListSD;
                    selectFile(fallbackRow, fallbackSD);
                    selectedFileName = fallbackRow.querySelector('td').innerText;
                } else {
                    // No rows left in either table
                    selectedFileName = "";
                }
            }
        } else if (selectedRow) {
            selectedFileName = selectedRow.querySelector('td').innerText;
        }

        pageBusy(true);

        const xhr = new XMLHttpRequest();
        xhr.open('POST', '/deleteFile', true);
        xhr.setRequestHeader('Content-Type', 'application/x-www-form-urlencoded');

        xhr.onload = function () {
            if (xhr.status === 200) {
                const response = JSON.parse(xhr.responseText);
                updateUsageBarInternal(response.usedInternal, response.totalInternal);
                if (sdCard) {
                    updateUsageBarSD(response.usedSD, response.totalSD);
                }
            } else if (xhr.status === 400) {
                try {
                    const response = JSON.parse(xhr.responseText);
                    showAlert('Failed to delete the file', response.error);
                } catch (e) {
                    // Do nothing
                }
            } else {
                showAlert('Failed to delete the file', 'Unknown Error');
            }
            pageBusy(false);
        };

        xhr.onerror = function () {
            showAlert('Failed to delete the file', 'No WiFi connection!<br>Ensure your device is on WiFi mode and connected');
            pageBusy(false);
        };

        xhr.send(JSON.stringify({
            del: fileName,
            sel: selectedFileName,
            SD: sdCard
        }));
    }
}

function formatBytes(num) {
    return num.toString().replace(/\B(?=(\d{3})+(?!\d))/g, ",");
}

function updateUsageBarInternal(usedBytes, totalBytes) {
    usedInternal = usedBytes;
    totalInternal = totalBytes;
    const percentageUsed = (usedBytes / totalBytes) * 100;
    const usageFillInternal = document.getElementById('usageFillInternal');

    // Set the width of usageFillInternal based on percentage used
    usageFillInternal.style.width = percentageUsed + '%';

    // Interpolate color based on percentage used
    const color = interpolateColor(percentageUsed);
    usageFillInternal.style.backgroundColor = color;

    // Update the usage text with formatted numbers
    const usageTextInternal = document.getElementById('usageTextInternal');
    usageTextInternal.innerHTML = `${percentageUsed.toFixed(2)}% used (${formatBytes(usedBytes)}/${formatBytes(totalBytes)} Bytes)`;
}

function updateUsageBarSD(usedBytes, totalBytes) {
    usedSD = usedBytes;
    totalSD = totalBytes;
    const percentageUsed = (usedBytes / totalBytes) * 100;
    const usageFillSD = document.getElementById('usageFillSD');

    // Set the width of usageFillSD based on percentage used
    usageFillSD.style.width = percentageUsed + '%';

    // Interpolate color based on percentage used
    const color = interpolateColor(percentageUsed);
    usageFillSD.style.backgroundColor = color;

    // Update the usage text with formatted numbers
    const usageTextSD = document.getElementById('usageTextSD');
    usageTextSD.innerHTML = `${percentageUsed.toFixed(2)}% used (${formatBytes(usedBytes)}/${formatBytes(totalBytes)} Bytes)`;
}

function interpolateColor(percentage) {
    // Define the colors for the start (green) and end (red)
    const startColor = { r: 76, g: 175, b: 80 }; // Green
    const midColor = { r: 255, g: 230, b: 0 }; // Yellow for around 90%
    const endColor = { r: 255, g: 82, b: 82 }; // Red

    let color;

    // Calculate the ratio based on the defined thresholds
    if (percentage < 80) {
        // Keep green
        color = startColor;
    } else if (percentage <= 90) {
        // Transition from green to yellow to red
        const ratio = (percentage - 80) / 10; // Ratio from 0 to 1 over the last 10%
        const r = Math.round(startColor.r + (midColor.r - startColor.r) * (ratio ));
        const g = Math.round(startColor.g + (midColor.g - startColor.g) * (ratio ));
        const b = Math.round(startColor.b + (midColor.b - startColor.b) * (ratio ));
        color = { r, g, b };
    } else {
        // Transition from green to yellow to red
        const ratio = (percentage - 90) / 10; // Ratio from 0 to 1 over the last 10%
        const r = Math.round(midColor.r + (endColor.r - midColor.r) * (ratio ));
        const g = Math.round(midColor.g + (endColor.g - midColor.g) * (ratio ));
        const b = Math.round(midColor.b + (endColor.b - midColor.b) * (ratio ));
        color = { r, g, b };
    }

    return `rgb(${color.r}, ${color.g}, ${color.b})`;
}

function checkFileRequirement(file, sdCard){
    // Check file format
    if (!file.name.endsWith('.elf')) {
        showAlert('Failed to upload file', 'Please upload an .elf file');
        return false;
    }

    if (file.name.length > 32){
        showAlert('Failed to upload file', 'Maximum file name is 32 characters');
        return false;
    }

    // Check file size limit
    if (sdCard){
        if (SD){
            if (file.size > totalSD - usedSD - 10000){
                showAlert('Failed to upload file', 'File size exceeds the SD card remaining storage capacity');
                return false;
            }
        } else {
            showAlert('Failed to upload file', 'No SD card detected');
            return false;
        }
    } else {
        if (file.size > totalInternal - usedInternal - 10000){
            showAlert('Failed to upload file', 'File size exceeds the device remaining storage capacity');
            return false;
        }
    }

    const fileListInternal = document.getElementById("fileListInternal");
    const fileListSD = document.getElementById("fileListSD");
    // Get all rows from both tables
    const internalRows = fileListInternal.querySelectorAll('tr');
    const sdRows = fileListSD.querySelectorAll('tr');
    // Total number of files combined
    const totalFiles = internalRows.length + sdRows.length;
    if (totalFiles >= 100) {
        showAlert('Failed to upload file', 'The device can only store 100 firmwares max');
        return false;
    }
    const fileName = file.name.slice(0, -4);

    // Check duplicate in internal files
    for (let i = 0; i < internalRows.length; i++) {
        const cells = internalRows[i].querySelectorAll("td");
        if (cells.length > 0 && cells[0].innerText === fileName) {
            showAlert('Failed to upload file', 'File already exists in Internal storage. Please choose a different file');
            return false;
        }
    }

    // Check duplicate in SD card files
    for (let i = 0; i < sdRows.length; i++) {
        const cells = sdRows[i].querySelectorAll("td");
        if (cells.length > 0 && cells[0].innerText === fileName) {
            showAlert('Failed to upload file', 'File already exists in SD card. Please choose a different file');
            return false;
        }
    }
    return true;
}

function handleFileInput(event, sdCard) {
    const files = event.target.files; // Get the files from the input

    // Check if more than one file is selected
    if (files.length > 1) {
        showAlert('Failed to upload file', 'Only one file upload is allowed at a time. Please select a single file.');
        return; // Exit the function if more than one file is selected
    }

    // Call the function to process the single file
    processFile(files[0], sdCard); // Process the first (and only) file
}

function processFile(file, sdCard) {
    // Check if the file meets the requirements
    if (!checkFileRequirement(file, sdCard)) {
        return; // Exit if the file doesn't meet the requirements
    }
    // Create a FormData object and add the file
    const formData = new FormData();
    formData.append('file', file);

    // Add the file details to the table
    addFileToTable(file.name, null, null, null, sdCard);
    // Proceed to upload the file
    uploadFile(formData, sdCard);
}

function uploadFile(formData, sdCard) {
    // Create a new XMLHttpRequest
    const xhr = new XMLHttpRequest();
    xhr.open('POST', '/uploadFile', true);
    xhr.setRequestHeader("X-Storage-Type", sdCard ? "sd" : "in");
    xhr.onload = function() {
        if (xhr.status === 200) {
            // Parse the JSON response from the server
            const response = JSON.parse(xhr.responseText);
            removePendingRow(sdCard);
            if (response.error === undefined){
                addFileToTable(response.fileName, response.hexSize, response.eepSize, response.chipName, sdCard);
                // Update the storage usage bar based on the response
                updateUsageBarInternal(response.usedInternal, response.totalInternal);
                if (SD){
                    updateUsageBarSD(response.usedSD, response.totalSD);
                }
            } else {
                showAlert('Failed to upload file', response.error);  // Log the error message               
            }
        } else {
            // Handle the server response for file already existing or any other error
            try {
                showAlert('Failed to upload file', response.error);  // Log the error message
            } catch (e) {
                // Do nothing on error
            }
            xhr.abort(); // Abort the upload if the upload is rejected
            removePendingRow(sdCard);
        }
        // Reset the page state when the upload is finished
        pageBusy(false);
        uploadingBusy(false);
    };

    
    xhr.onerror = function() {
        showAlert('Failed to upload file', 'No WiFi connection!<br>Ensure your device is on WiFi mode and connected');
        pageBusy(false); // Reset the page state in case of an error
        uploadingBusy(false);
    };

    // Set the page to busy state while the upload is in progress
    pageBusy(true);
    uploadingBusy(true);

    // Send the FormData object containing the file
    xhr.send(formData);
}

function dragFileHandle(event, sdCard) {
    event.preventDefault(); // Prevent default behavior of the drop event

    const files = event.dataTransfer.files; // Get the files from the drop event

    // Check if more than one file is selected
    if (files.length > 1) {
        showAlert('Failed to upload file', 'Only one file upload is allowed at a time. Please select a single file.');
        return; // Exit the function if more than one file is selected
    }

    // Call the function to process the single file
    processFile(files[0], sdCard); // Process the first (and only) file
}

function updateFirmwareVersion(version) {
    const firmwareVersionElement = document.getElementById('firmwareVersion');
    if (firmwareVersionElement) {
        firmwareVersionElement.textContent = version; // Update the displayed firmware version
    }
}

// Handle file selection from the file input
function handleFirmwareInput(event) {
    event.preventDefault(); // Prevent default behavior of the drop event
    const files = event.dataTransfer.files; // Get the files from the drop event

    if (files.length > 2) {
        showAlert('Failed to update firmware', 'Maximum 2 files are allowed at a time. Please retry.');
        return;
    }

    // Convert FileListInternal to an array
    const fileQueue = Array.from(files);
    const uploadResults = {}; // To store success/failure for each file

    // Start uploading the first file
    uploadNextFile(fileQueue, uploadResults);
}

// Upload firmware via drag-and-drop or file input
function updateDeviceFirmware(event) {
    event.preventDefault(); // Prevent default behavior of the drop event
    const files = event.dataTransfer.files; // Get the files from the drop event

    if (files.length > 2) {
        showAlert('Failed to update firmware', 'Maximum 2 files are allowed at a time. Please retry.');
        return;
    }

    // Convert FileListInternal to an array
    const fileQueue = Array.from(files);
    const uploadResults = {}; // To store success/failure for each file

    // Start uploading the first file
    uploadNextFile(fileQueue, uploadResults);
}

// Function to upload files sequentially
function uploadNextFile(queue, uploadResults) {
    if (queue.length === 0) {
        // When all files are processed, show the final result
        showFinalUploadStatus(uploadResults);
        return;
    }

    const file = queue.shift(); // Get the next file from the queue
    if (!file.name.endsWith('.bin')) {
        uploadResults[file.name] = "Invalid file format";
        uploadNextFile(queue, uploadResults); // Continue to next file
        return;
    }

    pageBusy(true);
    uploadingBusy(true);

    const formData = new FormData();
    formData.append('file', file);

    const xhr = new XMLHttpRequest();
    xhr.open('POST', '/updateDeviceFirmware', true);

    xhr.onload = function () {
        pageBusy(false);
        uploadingBusy(false);

        try {
            // Ensure the server response is valid JSON
            const response = xhr.responseText ? JSON.parse(xhr.responseText) : {};

            if (xhr.status === 200 && response.error == undefined) {
                uploadResults[file.name] = "Success";
            } else {
                uploadResults[file.name] = response.error || "Unknown error";
            }
        } catch (e) {
            uploadResults[file.name] = "Invalid server response"; // This is triggered if JSON parsing fails
        }

        uploadNextFile(queue, uploadResults); // Continue to the next file
    };

    xhr.onerror = function () {
        uploadResults[file.name] = "No WiFi connection";
        pageBusy(false);
        uploadingBusy(false);
        uploadNextFile(queue, uploadResults); // Continue to next file
    };

    xhr.send(formData);
}

// Function to show final status message after both uploads
function showFinalUploadStatus(results) {
    let successList = [];
    let failureList = [];

    for (const [fileName, status] of Object.entries(results)) {
        if (status === "Success") {
            successList.push(fileName);
        } else {
            failureList.push(`${fileName}: ${status}`);
        }
    }

    let message = "";
    if (successList.length > 0) {
        message += `Successfully updated: <b>${successList.join(", ")}</b><br>`;
    }
    if (failureList.length > 0) {
        message += `Failed to update: <b>${failureList.join(", ")}</b>`;
    } else {
        message += "Restart the device to install the new firmware";
    }
    showAlert("Firmware update completed", message);
}

function toggleEngineerMode() {
    const engineerToggle = document.getElementById('engineerToggle');
    const originalState = engineerToggle.checked; // Store the original state
    pageBusy(true);
    const xhr = new XMLHttpRequest();
    xhr.open('POST', '/engineerMode', true);
    xhr.setRequestHeader('Content-Type', 'application/x-www-form-urlencoded');
    xhr.onload = function() {
        if (xhr.status === 200) {

        } else if (xhr.status === 400) {
            try {
                showAlert('Failed to toggle engineer mode', response.error);  // Log the error message
            } catch (e) {
                // Do nothing on error
            }
            engineerToggle.checked = !originalState; // Revert to the original state on error
        } else {
            showAlert('Failed to toggle engineer mode', 'Unknown Error');
            engineerToggle.checked = !originalState; // Revert to the original state on error
        }
        pageBusy(false); // Reset the page state
    };

    xhr.onerror = function() {
        showAlert('Failed to toggle engineer mode', 'No WiFi connection!<br>Ensure your device is on WiFi mode and connected');
        engineerToggle.checked = !originalState; // Revert to the original state on error
        pageBusy(false); // Reset the page state
    };

    // Send the selected file name in the request body as JSON
    xhr.send(JSON.stringify({ 
        engineer: engineerToggle.checked  // Use the selected file name from the row
    }));
}

function toggleHVMode() {
    const HVToggle = document.getElementById('HVToggle');
    const originalState = HVToggle.checked; // Store the original state
    pageBusy(true);
    const xhr = new XMLHttpRequest();
    xhr.open('POST', '/HVMode', true);
    xhr.setRequestHeader('Content-Type', 'application/x-www-form-urlencoded');
    xhr.onload = function() {
        if (xhr.status === 200) {

        } else if (xhr.status === 400) {
            try {
                showAlert('Failed to toggle 5V mode', response.error);  // Log the error message
            } catch (e) {
                // Do nothing on error
            }
            HVToggle.checked = !originalState; // Revert to the original state on error
        } else {
            showAlert('Failed to toggle 5V mode', 'Unknown Error');
            HVToggle.checked = !originalState; // Revert to the original state on error
        }
        pageBusy(false); // Reset the page state
    };

    xhr.onerror = function() {
        showAlert('Failed to toggle 5V mode', 'No WiFi connection!<br>Ensure your device is on WiFi mode and connected');
        HVToggle.checked = !originalState; // Revert to the original state on error
        pageBusy(false); // Reset the page state
    };

    // Send the selected file name in the request body as JSON
    xhr.send(JSON.stringify({ 
        HV: HVToggle.checked  // Use the selected file name from the row
    }));
}

function updateLEDBrightness(b){
    const brightness = document.getElementById('LEDBrightnessSlider');
    const brightnessLabel = document.getElementById('LEDBrightnessSliderValue');
    pageBusy(true);
    const xhr = new XMLHttpRequest();
    xhr.open('POST', '/LEDBrightness', true);
    xhr.setRequestHeader('Content-Type', 'application/x-www-form-urlencoded');
    xhr.onload = function() {
        if (xhr.status === 200) {
            brightness.value = b;
            brightnessLabel.innerHTML = b + "%";
            currentLEDBrightness = b;
        } else if (xhr.status === 400) {
            try {
                showAlert('Failed to change LED brightness', response.error);  // Log the error message
            } catch (e) {
                // Do nothing on error
            }
            brightness.value = currentLEDBrightness; // Revert to the original state on error
            brightnessLabel.innerHTML = currentLEDBrightness + "%";
        } else {
            showAlert('Failed to change LED brightness', 'Unknown Error');
            brightness.value = currentLEDBrightness; // Revert to the original state on error
            brightnessLabel.innerHTML = currentLEDBrightness + "%";
        }
        pageBusy(false); // Reset the page state
    };

    xhr.onerror = function() {
        showAlert('Failed to change LED brightness', 'No WiFi connection!<br>Ensure your device is on WiFi mode and connected');
        brightness.value = currentLEDBrightness; // Revert to the original state on error
        brightnessLabel.innerHTML = currentLEDBrightness + "%";
        pageBusy(false); // Reset the page state
    };

    // Send the selected file name in the request body as JSON
    xhr.send(JSON.stringify({ 
        led_brightness: parseInt(brightness.value, 10)  // Use the selected file name from the row
    }));
}

function updateScreenBrightness(b){
    const brightness = document.getElementById('ScreenBrightnessSlider');
    const brightnessLabel = document.getElementById('ScreenBrightnessSliderValue');
    pageBusy(true);
    const xhr = new XMLHttpRequest();
    xhr.open('POST', '/screenBrightness', true);
    xhr.setRequestHeader('Content-Type', 'application/x-www-form-urlencoded');
    xhr.onload = function() {
        if (xhr.status === 200) {
            brightness.value = b;
            brightnessLabel.innerHTML = b + "%";
            currentScreenBrightness = b;
        } else if (xhr.status === 400) {
            try {
                showAlert('Failed to change Screen brightness', response.error);  // Log the error message
            } catch (e) {
                // Do nothing on error
            }
            brightness.value = currentScreenBrightness; // Revert to the original state on error
            brightnessLabel.innerHTML = currentScreenBrightness + "%";
        } else {
            showAlert('Failed to change Screen brightness', 'Unknown Error');
            brightness.value = currentScreenBrightness; // Revert to the original state on error
            brightnessLabel.innerHTML = currentScreenBrightness + "%";
        }
        pageBusy(false); // Reset the page state
    };

    xhr.onerror = function() {
        showAlert('Failed to change Screen brightness', 'No WiFi connection!<br>Ensure your device is on WiFi mode and connected');
        brightness.value = currentScreenBrightness; // Revert to the original state on error
        brightnessLabel.innerHTML = currentScreenBrightness + "%";
        pageBusy(false); // Reset the page state
    };

    // Send the selected file name in the request body as JSON
    xhr.send(JSON.stringify({ 
        screen_brightness: parseInt(brightness.value, 10)  // Use the selected file name from the row
    }));
}

function updateSleepTimer(b){
    const sleepTimer = document.getElementById('SleepTimerSlider');
    const sleepTimerLabel = document.getElementById('SleepTimerSliderValue');
    pageBusy(true);
    const xhr = new XMLHttpRequest();
    xhr.open('POST', '/sleepTimer', true);
    xhr.setRequestHeader('Content-Type', 'application/x-www-form-urlencoded');
    xhr.onload = function() {
        if (xhr.status === 200) {
            sleepTimer.value = b;
            sleepTimerLabel.innerHTML = b + "m";
            currentSleepTimer = b;
        } else if (xhr.status === 400) {
            try {
                showAlert('Failed to change Sleep Timer', response.error);  // Log the error message
            } catch (e) {
                // Do nothing on error
            }
            sleepTimer.value = currentSleepTimer; // Revert to the original state on error
            sleepTimerLabel.innerHTML = currentSleepTimer + "%";
        } else {
            showAlert('Failed to change Sleep Timer', 'Unknown Error');
            sleepTimer.value = currentSleepTimer; // Revert to the original state on error
            sleepTimerLabel.innerHTML = currentSleepTimer + "%";
        }
        pageBusy(false); // Reset the page state
    };

    xhr.onerror = function() {
        showAlert('Failed to change Sleep Timer', 'No WiFi connection!<br>Ensure your device is on WiFi mode and connected');
        sleepTimer.value = currentSleepTimer; // Revert to the original state on error
        sleepTimerLabel.innerHTML = currentSleepTimer + "%";
        pageBusy(false); // Reset the page state
    };

    // Send the selected file name in the request body as JSON
    xhr.send(JSON.stringify({ 
        sleep_timer: parseInt(sleepTimer.value, 10)  // Use the selected file name from the row
    }));
}

function updateDeviceName(deviceName) {
    if (deviceName.length > 32){
        showAlert('Failed to set device name', 'Maximum device name is 32 characters');
    } else {
        const xhr = new XMLHttpRequest();
        xhr.open("POST", "/updateName", true);  // Adjust URL as needed for server endpoint
        xhr.setRequestHeader('Content-Type', 'application/x-www-form-urlencoded');  // Set content type to JSON
        xhr.onload = function() {
            if (xhr.status === 200) {
                currentDeviceName = deviceName;
            } else if (xhr.status === 400) {
                try {
                    showAlert('Failed to set device name', response.error);  // Log the error message
                } catch (e) {
                    // Do nothing on error
                }
                setDeviceName(currentDeviceName);
            } else {
                showAlert('Failed to set device name', 'Unknown Error');
                
                setDeviceName(currentDeviceName);
            }
            pageBusy(false); // Reset the page state
        };

        xhr.onerror = function() {
            showAlert('Failed to set device name', 'No WiFi connection!<br>Ensure your device is on WiFi mode and connected');
            setDeviceName(currentDeviceName);
            pageBusy(false); // Reset the page state
        };

        // Send the request with the JSON payload
        xhr.send(JSON.stringify({
            name: deviceName  // Send the device name in JSON format
        }));
    }
}

function setDeviceName(name) {
    document.getElementById("deviceName").value = name;
    document.title = name; 
    document.getElementById("page-title").innerText = name;
}

function showAlert(title, body) {
    const alertElement = document.getElementById('customAlert');
    const titleElement = alertElement.querySelector('h3');  // Target the title element
    const bodyElement = alertElement.querySelector('p');    // Target the body element
    
    // Set the title and body dynamically
    titleElement.innerHTML = title;
    bodyElement.innerHTML = body;
    
    // Display the alert box
    alertElement.style.display = 'flex';
    document.body.classList.add('alert-active');
}

function closeAlert() {
    // Hide the alert box when the button is clicked
    document.getElementById('customAlert').style.display = 'none';
    document.body.classList.remove('alert-active');
}

document.getElementById('fileInputInternal').addEventListener('change', (event) => {
  handleFileInput(event, false);
});
document.getElementById('dropAreaInternal').addEventListener('click', function() {
    document.getElementById('fileInputInternal').click(); // Trigger the file input click
});
document.getElementById('fileInputSD').addEventListener('change', (event) => {
  handleFileInput(event, false);
});
document.getElementById('dropAreaSD').addEventListener('click', function() {
    document.getElementById('fileInputSD').click(); // Trigger the file input click
});
document.getElementById('firmwareInput').addEventListener('change', handleFirmwareInput);
document.getElementById('firmwareDropArea').addEventListener('click', function() {
    document.getElementById('firmwareInput').click(); // Trigger the file input click
});
// Prevent default drag behaviors for better UX
document.getElementById('dropAreaInternal').addEventListener('dragover', (event) => {
    event.preventDefault();
});
document.getElementById('dropAreaInternal').addEventListener('dragleave', (event) => {
    event.preventDefault();
});
document.getElementById('dropAreaSD').addEventListener('dragover', (event) => {
    event.preventDefault();
});
document.getElementById('dropAreaSD').addEventListener('dragleave', (event) => {
    event.preventDefault();
});

document.getElementById('firmwareDropArea').addEventListener('dragover', (event) => {
    event.preventDefault();
});
document.getElementById('firmwareDropArea').addEventListener('dragleave', (event) => {
    event.preventDefault();
});

document.getElementById("deviceName").addEventListener("keypress", function(event) {
    if (event.key === "Enter") {
        updateDeviceName(this.value);
    }
});

document.getElementById("deviceName").addEventListener("blur", function() {
    updateDeviceName(this.value);
});

let usedInternal = 0;
let totalInternal = 0;
let SD = false;
let usedSD = 0;
let totalSD = 0;
let currentDeviceName = "UPDI ProFlasher"; 
let currentLEDBrightness = 0;
let currentScreenBrightness = 0;
let currentSleepTimer = 0;
// Call the function to fetch initial data when the page loads
function onReady(fn) {
  if (document.readyState === "complete" || document.readyState === "interactive") {
    // DOM is already ready
    setTimeout(fn, 1);
  } else {
    // Wait for DOM to load
    document.addEventListener("DOMContentLoaded", fn);
  }
}

onReady(fetchInitialData);


