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
        const usageBar = document.getElementById('usageBar');
        if (usageBar) {
            usageBar.style.display = 'none'; // Hide the usage bar
        }
        const usageText = document.getElementById('usageText');
        if (usageText) {
            usageText.style.display = 'none'; // Hide the usage bar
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
        const usageBar = document.getElementById('usageBar');
        if (usageBar) {
            usageBar.style.display = 'block'; // Show the usage bar again
        }
        
        const usageText = document.getElementById('usageText');
        if (usageText) {
            usageText.style.display = 'block'; // Show the usage text again
        }


    }
}

function uploadingBusy(busy){
    const uploadSections = document.querySelectorAll('#uploadSection');
    
    uploadSections.forEach(uploadSection => {
        uploadSection.style.display = busy ? 'none' : 'block'; // Toggle display based on busy state
    });
}

function updateTable(fileDataArray, selectedFile) {
    const fileList = document.getElementById('fileList'); // Get tbody element of the file table

    // Clear the current table content
    fileList.innerHTML = "";

    // Loop through the provided file data array to populate the table
    fileDataArray.forEach(fileData => {
        addFileToTable(
            fileData.fileName,  // File name
            fileData.hexSize,   // .hex size
            fileData.eepSize,   // .eep size
            fileData.chipName   // Chip name
        );
    });

    // Highlight the selected row
    const rows = fileList.querySelectorAll('tr'); // Get all table rows
    rows.forEach(row => {
        const nameCell = row.querySelector('td'); // Get the first cell which contains the firmware name
        if (nameCell && nameCell.textContent === selectedFile) {
            selectFile(row); // Use the selectFile function to highlight the matching row
        }
    });
}

function removePendingRow(){
    // Get the table body element
    const fileList = document.getElementById("fileList");

    // Get all rows in the file list
    const rows = fileList.querySelectorAll('tr'); // Get all table rows

    // Check if there are any rows to remove
    if (rows.length > 0) {
        // Remove the last row
        fileList.removeChild(rows[rows.length - 1]);
    }
}

function addFileToTable(fileName, hexValue, eepValue, chipName) {
    const fileList = document.getElementById('fileList'); // Get tbody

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
        hexCell.textContent = formatBytes(hexValue) + " Bytes"; // Updated to accept hex value
        newRow.appendChild(hexCell);
    }
    
    if (eepValue === null){
        const loadingCell = document.createElement('td');
        loadingCell.innerHTML = '<div class="spinner"></div>'; // Add spinner div
        newRow.appendChild(loadingCell);
    } else {
        const eepCell = document.createElement('td');
        eepCell.textContent = formatBytes(eepValue) + " Bytes"; // Updated to accept eep value
        newRow.appendChild(eepCell);
    }
    
    if (chipName === null){
        const loadingCell = document.createElement('td');
        loadingCell.innerHTML = '<div class="spinner"></div>'; // Add spinner div
        newRow.appendChild(loadingCell);
    } else {
        const chipCell = document.createElement('td');
        chipCell.textContent = chipName; // Updated to accept chip name
        newRow.appendChild(chipCell);
    }
    

    const deleteCell = document.createElement('td');
    deleteCell.className = "delete-icon";
    deleteCell.innerHTML = "🗑️";
    deleteCell.onclick = function(event) { deleteFile(event, fileName); };
    newRow.appendChild(deleteCell);

    // Append the new row to the file list
    fileList.appendChild(newRow);
}

function openTab(tabName, element) {
    const tabContents = document.querySelectorAll('.tab-content');
    tabContents.forEach(content => content.classList.remove('active-content'));

    const tabs = document.querySelectorAll('nav a');
    tabs.forEach(tab => tab.classList.remove('active'));

    document.getElementById(tabName).classList.add('active-content');
    element.classList.add('active');
}

function selectFile(row){
    const rows = document.querySelectorAll('#fileList tr');
    rows.forEach(r => r.classList.remove('selected'));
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
            updateTable(response.firmwareArray, response.selectedFirmware);
            updateUsageBar(response.usedSpace, response.totalSpace); // Update with used and total bytes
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

function deleteFile(event, fileName) {
    event.stopPropagation();
    
    const row = event.target.closest('tr'); // Get the row to be deleted
    if (row) {
        const fileList = document.getElementById('fileList'); // Get tbody element of the file table
        const rows = fileList.querySelectorAll('tr'); // Get all table rows
        const rowIndex = Array.from(rows).indexOf(row); // Find the index of the row to be deleted
        const selectedRow = document.querySelector('#fileList .selected'); // Get the currently selected row
        const isSelectedRow = selectedRow === row; // Check if the deleted row is the selected one
        let selectedFileName = ""; // Initialize as null

        row.remove(); // Remove the row from the table

        // Automatically select the nearest file after deletion
        if (isSelectedRow) {
            const row_count = rows.length - 1;
            if (row_count > 1) { // Ensure there's at least one row left
                const nearestRow = (rowIndex > 0) ? rows[rowIndex - 1] : rows[rowIndex]; // Select the row above if available
                selectFile(nearestRow); // Highlight the nearest file
                selectedFileName = nearestRow.querySelector('td').innerText; // Get the selected file name
            } else if (rows.length > 1) {
                selectFile(rows[1]); // If only one row remains, select it
                selectedFileName = rows[1].querySelector('td').innerText; // Get the selected file name
            }
        } else {
            // Keep the currently selected file if the deleted row is not the selected one
            selectedFileName = selectedRow.querySelector('td').innerText; // Set the name of the still selected file, or empty if none
        }
        
        pageBusy(true);

        // Send AJAX request to ESP32 to delete the file from LittleFS
        const xhr = new XMLHttpRequest();
        xhr.open('POST', '/deleteFile', true);
        xhr.setRequestHeader('Content-Type', 'application/x-www-form-urlencoded');
        xhr.onload = function() {
            if (xhr.status === 200) {
                // Parse the response JSON
                const response = JSON.parse(xhr.responseText);
                // Update the storage usage in the progress bar
                updateUsageBar(response.usedSpace, response.totalSpace);
            } else if (xhr.status === 400) {
                try {
                    showAlert('Failed to delete the file', response.error);  // Log the error message
                } catch (e) {
                    // Do nothing on error
                }
            } else {
                showAlert('Failed to delete the file', 'Unknown Error');
            }
            pageBusy(false); // Reset the page state
        };

        xhr.onerror = function() {
            showAlert('Failed to delete the file', 'No WiFi connection!<br>Ensure your device is on WiFi mode and connected');
            pageBusy(false); // Reset the page state
        };

        // Ensure the selected file name is always packed into the request
        xhr.send(JSON.stringify({ 
            del: fileName, 
            sel: selectedFileName  // Use an empty string if selectedFileName is null
        }));
    }
}

function formatBytes(num) {
    return num.toString().replace(/\B(?=(\d{3})+(?!\d))/g, ",");
}

function updateUsageBar(usedBytes, totalBytes) {
    usedSpace = usedBytes;
    totalSpace = totalBytes;
    const percentageUsed = (usedBytes / totalBytes) * 100;
    const usageFill = document.getElementById('usageFill');

    // Set the width of usageFill based on percentage used
    usageFill.style.width = percentageUsed + '%';

    // Interpolate color based on percentage used
    const color = interpolateColor(percentageUsed);
    usageFill.style.backgroundColor = color;

    // Update the usage text with formatted numbers
    const usageText = document.getElementById('usageText');
    usageText.innerHTML = `${percentageUsed.toFixed(2)}% used (${formatBytes(usedBytes)}/${formatBytes(totalBytes)} Bytes)`;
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

function checkFileRequirement(file){
    // Check file format
    if (!file.name.endsWith('.elf')) {
        showAlert('Failed to upload file', 'Please upload an .elf file');
        return false;
    }

    // Check file size limit
    if (file.size > totalSpace - usedSpace - 10000){
        showAlert('Failed to upload file', 'File size exceeds the device remaining storage capacity');
        return false;
    }

    if (file.name.length > 32){
        showAlert('Failed to upload file', 'Maximum file name is 32 characters');
        return false;
    }

    

    const fileList = document.getElementById("fileList");
    const rows = fileList.querySelectorAll('tr'); // Get all table rows
    if (rows.length > 100){
        showAlert('Failed to upload file', 'The device can only store 100 firmwares max');
        return false;
    }
    const fileName = file.name.slice(0, -4);
    // Loop through each row to find the matching file name
    for (let i = 0; i < rows.length; i++) {
        const cells = rows[i].querySelectorAll("td");

        // Assuming the first cell contains the file name
        if (cells.length > 0 && cells[0].innerText === fileName) {
            showAlert('Failed to upload file', 'File already exists. Please choose a different file');
            return false;
        }
    }
    return true;
}

function handleFileInput(event) {
    const files = event.target.files; // Get the files from the input

    // Check if more than one file is selected
    if (files.length > 1) {
        showAlert('Failed to upload file', 'Only one file upload is allowed at a time. Please select a single file.');
        return; // Exit the function if more than one file is selected
    }

    // Call the function to process the single file
    processFile(files[0]); // Process the first (and only) file
}

function processFile(file) {
    // Check if the file meets the requirements
    if (!checkFileRequirement(file)) {
        return; // Exit if the file doesn't meet the requirements
    }
    // Create a FormData object and add the file
    const formData = new FormData();
    formData.append('file', file);
    // Add the file details to the table
    addFileToTable(file.name, null, null, null);
    // Proceed to upload the file
    uploadFile(formData);
}

function uploadFile(formData) {
    // Create a new XMLHttpRequest
    const xhr = new XMLHttpRequest();
    xhr.open('POST', '/uploadFile', true);

    xhr.onload = function() {
        if (xhr.status === 200) {
            // Parse the JSON response from the server
            const response = JSON.parse(xhr.responseText);
            removePendingRow();
            if (response.error === undefined){
                addFileToTable(response.fileName, response.hexSize, response.eepSize, response.chipName);
                // Update the storage usage bar based on the response
                updateUsageBar(response.usedSpace, response.totalSpace);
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
            removePendingRow();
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

function dragFileHandle(event) {
    event.preventDefault(); // Prevent default behavior of the drop event

    const files = event.dataTransfer.files; // Get the files from the drop event

    // Check if more than one file is selected
    if (files.length > 1) {
        showAlert('Failed to upload file', 'Only one file upload is allowed at a time. Please select a single file.');
        return; // Exit the function if more than one file is selected
    }

    // Call the function to process the single file
    processFile(files[0]); // Process the first (and only) file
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

    // Convert FileList to an array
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

    // Convert FileList to an array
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

document.getElementById('fileInput').addEventListener('change', handleFileInput);
document.getElementById('dropArea').addEventListener('click', function() {
    document.getElementById('fileInput').click(); // Trigger the file input click
});
document.getElementById('firmwareInput').addEventListener('change', handleFirmwareInput);
document.getElementById('firmwareDropArea').addEventListener('click', function() {
    document.getElementById('firmwareInput').click(); // Trigger the file input click
});
// Prevent default drag behaviors for better UX
document.getElementById('dropArea').addEventListener('dragover', (event) => {
    event.preventDefault();
});
document.getElementById('dropArea').addEventListener('dragleave', (event) => {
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

let usedSpace = 0;
let totalSpace = 0;
let currentDeviceName = "UPDI ProFlasher"; 
let currentLEDBrightness = 0;
let currentScreenBrightness = 0;
let currentSleepTimer = 0;
// Call the function to fetch initial data when the page loads
window.onload = fetchInitialData;


