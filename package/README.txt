thBem - equipotential and field lines in an electrolytic trough,
        and field lines of magnets

Start

  1. Run the program:   thbem   (Windows: thbem.exe)
  2. Open the address it prints in a browser: http://127.0.0.1:8080
  3. Ctrl+C ends the program.

  thbem -i examples/everything.json     starts with an example
  thbem -i examples/magnets-coil.json   starts with an electromagnet
  thbem -p 8090                         uses another port
  thbem --help                          shows all options

The program is not signed, so your system may refuse to start the download.

  macOS:    run this once in the folder of the program:
            xattr -d com.apple.quarantine thbem
            and start it with ./thbem
  Windows:  choose "More info" and then "Run anyway".

Nothing has to be installed. The program does not access the internet, and
only your own computer can connect to it.

More information and source code: https://github.com/thorstendb/thBem
Licenses: LICENSE.txt and the folder licenses
