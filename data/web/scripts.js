function pageBusy(busy){
    if (busy === true){
        // Disable the body
        document.body.style.pointerEvents = 'none';
        document.body.style.opacity = '0.5'; // Dim the screen
        // Create a loading cell
        const loadingCell = document.createElement('td');
        loadingCell.className = "loading"; // Add a class for styling
        loadingCell.innerHTML = '<div class="spinner"></div>'; // Add spinner div

        // Insert the loading cell into the usage section
        const usageSection = document.querySelector('.usage-section'); // Adjust as needed
        usageSection.appendChild(loadingCell);
        // Hide the usage barsss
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
        const loadingCells = document.querySelectorAll('.loading');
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

function openTab(tabName, element) {
    const tabContents = document.querySelectorAll('.tab-content');
    tabContents.forEach(content => content.classList.remove('active-content'));

    const tabs = document.querySelectorAll('nav a');
    tabs.forEach(tab => tab.classList.remove('active'));

    document.getElementById(tabName).classList.add('active-content');
    element.classList.add('active');
}

function selectFile(row) {
    const rows = document.querySelectorAll('#fileList tr');
    rows.forEach(r => r.classList.remove('selected'));
    row.classList.add('selected');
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

        row.remove(); // Remove the row from the table

        // Automatically select the nearest file after deletion
        if (isSelectedRow){
            const row_count = rows.length-1;
            if (row_count > 1) { // Ensure there's at least one row left
                const nearestRow = (rowIndex > 0) ? rows[rowIndex - 1] : rows[rowIndex]; // Select the row above if available
                selectFile(nearestRow); // Highlight the nearest file
            } else {
                selectFile(rows[1]); // If only one row remains, select it
            }
        }
        pageBusy(true);
    }
    // Add code to handle file deletion in LittleFS here
}

function formatBytes(num) {
    return num.toString().replace(/\B(?=(\d{3})+(?!\d))/g, ",");
}

function updateUsageBar(usedBytes, totalBytes) {
    const percentageUsed = (usedBytes / totalBytes) * 100;
    const usageFill = document.getElementById('usageFill');

    // Set the width of usageFill based on percentage used
    usageFill.style.width = percentageUsed + '%';

    // Interpolate color based on percentage used
    const color = interpolateColor(percentageUsed);
    usageFill.style.backgroundColor = color;

    // Update the usage text with formatted numbers
    const usageText = document.getElementById('usageText');
    usageText.innerHTML = `${Math.round(percentageUsed)}% Used (${formatBytes(usedBytes)}/${formatBytes(totalBytes)} Bytes)`;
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
        alert('Invalid file format. Please upload a .elf file.');
        return false;
    }

    // Check file size limit
    if (file.size > 150000) {
        alert('File size exceeds the limit of 150,000 bytes.');
        return false;
    }
}

function handleFileInput(event) {
    const files = event.target.files; // Get the files from the input
    processFiles(files); // Call the function to process the files
}

// Function to process files
function processFiles(files) {
    // Loop through each file and process it
    for (let i = 0; i < files.length; i++) {
        const file = files[i]; // Get each file

        if (checkFileRequirement(file) === false){
            continue;       // move to next files
        }

        addFileToTable(file.name, file.size, null, null, null); 
        pageBusy(true);
    }
}

function uploadFile(event) {
    event.preventDefault(); // Prevent default behavior of the drop event

    const files = event.dataTransfer.files; // Get the files from the drop event

    // Loop through each file and process it
    for (let i = 0; i < files.length; i++) {
        const file = files[i]; // Get each file

        if (checkFileRequirement(file) === false){
            continue;       // move to next files
        }
        
        addFileToTable(file.name, file.size, null, null, null); 
        pageBusy(true);
    }
}

function addFileToTable(fileName, fileSize, hexValue, eepValue, chipName) {
    const fileList = document.getElementById('fileList'); // Get tbody

    // Create a new row and cells
    const newRow = document.createElement('tr');
    newRow.onclick = function() { selectFile(this); };

    const nameCell = document.createElement('td');
    nameCell.textContent = fileName;
    newRow.appendChild(nameCell);

    const sizeCell = document.createElement('td');
    sizeCell.textContent = formatBytes(fileSize) + " Bytes"; // Format file size
    newRow.appendChild(sizeCell);

    if (hexValue === null){
        const loadingCell = document.createElement('td');
        loadingCell.className = "loading"; // Add a class for styling
        loadingCell.innerHTML = '<div class="spinner"></div>'; // Add spinner div
        newRow.appendChild(loadingCell);
    } else {
        const hexCell = document.createElement('td');
        hexCell.textContent = formatBytes(hexValue) + " Bytes";; // Updated to accept hex value
        newRow.appendChild(hexCell);
    }
    
    if (eepValue === null){
        const loadingCell = document.createElement('td');
        loadingCell.className = "loading"; // Add a class for styling
        loadingCell.innerHTML = '<div class="spinner"></div>'; // Add spinner div
        newRow.appendChild(loadingCell);
    } else {
        const eepCell = document.createElement('td');
        eepCell.textContent = formatBytes(eepValue) + " Bytes";; // Updated to accept eep value
        newRow.appendChild(eepCell);
    }
    
    if (chipName === null){
        const loadingCell = document.createElement('td');
        loadingCell.className = "loading"; // Add a class for styling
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

function updateTable(fileDataArray, selectedFile) {
    const fileList = document.getElementById('fileList'); // Get tbody element of the file table

    // Clear the current table content
    fileList.innerHTML = "";

    // Loop through the provided file data array to populate the table
    fileDataArray.forEach(fileData => {
        addFileToTable(
            fileData.fileName,  // File name
            fileData.fileSize,  // File size in bytes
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

document.getElementById('fileInput').addEventListener('change', handleFileInput);
document.getElementById('dropArea').addEventListener('click', function() {
    document.getElementById('fileInput').click(); // Trigger the file input click
});
document.getElementById('fileInput').addEventListener('change', handleFirmwareInput);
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

function updateFirmwareVersion(version) {
    const firmwareVersionElement = document.getElementById('firmwareVersion');
    if (firmwareVersionElement) {
        firmwareVersionElement.textContent = version; // Update the displayed firmware version
    }
}

// Handle file selection from the file input
function handleFirmwareInput(event) {
    const files = event.target.files; // Get the selected files
    if (files.length > 0) {
        uploadFirmwareWithFiles(files[0]); // Call the upload function with the selected file
    }
}

// Upload firmware via drag-and-drop or file input
function uploadFirmware(event) {
    event.preventDefault(); // Prevent default behavior of the drop event
    const files = event.dataTransfer.files; // Get the files from the drop event
    if (files.length > 0) {
        uploadFirmwareWithFiles(files[0]); // Call the upload function with the dropped file
    }
}

// Common function to upload firmware with the selected file
function uploadFirmwareWithFiles(file) {
    if (file && file.name.endsWith('.bin')) { // Check if it's an .bin file

        // Add your upload logic here
    } else {
        alert('Please upload a valid .bin firmware file.');
    }
}

const fileDataArray = [
    {
        fileName: 'file1.elf',
        fileSize: 145000,  // Size in bytes
        hexSize: 24000,    // .hex size in bytes
        eepSize: 2000,     // .eep size in bytes
        chipName: 'ATmega328P'
    },
    {
        fileName: 'file2.elf',
        fileSize: 148500,  // Size in bytes
        hexSize: 23000,    // .hex size in bytes
        eepSize: 1500,     // .eep size in bytes
        chipName: 'ATmega2560'
    }
];

// Call the function to refresh the table with all data ready
updateTable(fileDataArray, fileDataArray[0]["fileName"]);
// Example usage
updateUsageBar(4000, 5000); // Update with used and total bytes
updateFirmwareVersion("2.1.1");