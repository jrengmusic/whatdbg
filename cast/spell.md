## index

+------------------+-----------------------------------+
| alias            | symbol                            |
+==================+===================================+
| @code            | ../../jam/cast/code.cast          |
| @cmake           | cmake.cast                        |
| @project-info    | ../project-info.md                |
| @modules         | ../../jam/modules.md              |
| @jam             | ../../jam/cast/jam.cast           |
| @ProjectInfo     | ../Source/generated/ProjectInfo.h |
| @CMakeLists      | ../CMakeLists.txt                 |
| @signing         | signing.md                        |
| @Entitlements    | ../entitlements.plist             |
| @installer       | installer.cast                    |
| @Distribution    | installer/mac/distribution.xml    |
| @Installer       | installer/win/installer.nsi       |
| @Gh              | ../gh.cmake                       |
| @LiblldbBundle   | ../liblldbBundle.cmake            |
| @Release         | ../RELEASE.md                     |
| @semicolon       | ;                                 |
| @source          | source.cast                       |
| @identifiers     | identifiers.md                    |
| @Identifiers     | ../Source/generated/Identifiers.h |
| @text            | text.md                           |
| @Text            | ../Source/generated/Text.h        |
| @binaryFiles     | files.md                          |
| @Files           | ../Source/generated/Files.h       |
| @GeneratedSource | ../Source/generated/Generated.cpp |
| @Generated       | ../Source/generated/Generated.h   |
+------------------+-----------------------------------+

## headers

+---------------+-------------------------------------------------------------------------------+----------------------------------------+
| file          | brief                                                                         | description                            |
+===============+===============================================================================+========================================+
| ProjectInfo.h | ```                                                                           | Product name and version.              |
|               | @file ProjectInfo.h                                                           |                                        |
|               | @brief Project metadata — the ProjectInfo namespace, generated.               |                                        |
|               | ```                                                                           |                                        |
+---------------+-------------------------------------------------------------------------------+----------------------------------------+
| Identifiers.h | ```                                                                           | Every Id:: name.                       |
|               | @file Identifiers.h                                                           |                                        |
|               | @brief whatdbg vocabulary.                                                    |                                        |
|               | ```                                                                           |                                        |
+---------------+-------------------------------------------------------------------------------+----------------------------------------+
| Text.h        | ```                                                                           | Diagnostic and token string constants. |
|               | @file Text.h                                                                  |                                        |
|               | @brief whatdbg message strings and string tokens.                             |                                        |
|               | ```                                                                           |                                        |
+---------------+-------------------------------------------------------------------------------+----------------------------------------+
| Files.h       | ```                                                                           | File names whatdbg reads.              |
|               | @file Files.h                                                                 |                                        |
|               | @brief whatdbg's own file names, referenced by the program.                   |                                        |
|               | ```                                                                           |                                        |
+---------------+-------------------------------------------------------------------------------+----------------------------------------+
| Generated.h   | ```                                                                           | Include umbrella for every generated   |
|               | @file Generated.h                                                             | header.                                |
|               | @brief whatdbg's generated-header umbrella — includes every generated header. |                                        |
|               | ```                                                                           |                                        |
+---------------+-------------------------------------------------------------------------------+----------------------------------------+

## output

+-----------------------------------------------+----------------------+-------------------------------------------+------------------+
| list                                          | separator            | structure                                 | file             |
+===============================================+======================+===========================================+==================+
| - [list]: @project-info:cmake                 | - [list]: @semicolon | @cmake:cmake                              | @CMakeLists      |
| - [list]: @project-info:project info          |                      |                                           |                  |
| - [list]: @signing:signing                    |                      |                                           |                  |
| - [list]: @modules:framework                  |                      |                                           |                  |
| - [list]: @project-info:release:stage=        | - [list]: @semicolon | - [list]: @cmake:mac                      |                  |
| - [list]: @project-info:release:stage=linker  | - [list]: @semicolon | - [list]: @cmake:mac                      |                  |
| - [list]: @project-info:debug:stage=          | - [list]: @semicolon | - [list]: @cmake:mac                      |                  |
| - [list]: @project-info:release:stage=        | - [list]: @semicolon | - [list]: @cmake:win                      |                  |
| - [list]: @project-info:release:stage=linker  | - [list]: @semicolon | - [list]: @cmake:win                      |                  |
| - [list]: @project-info:debug:stage=          | - [list]: @semicolon | - [list]: @cmake:win                      |                  |
| - [list]: @project-info:release:stage=        | - [list]: @semicolon | - [list]: @cmake:clangCl                  |                  |
| - [list]: @project-info:release:stage=linker  | - [list]: @semicolon | - [list]: @cmake:win                      |                  |
| - [list]: @project-info:debug:stage=          | - [list]: @semicolon | - [list]: @cmake:clangCl                  |                  |
| - [list]: @project-info:modules               |                      | - [list]: @jam:module                     |                  |
| - [list]: @project-info:help modules          |                      | - [list]: @jam:module                     |                  |
| - [list]: @project-info:modules               |                      | - [list]: @jam:module-link                |                  |
| - [list]: @project-info:help modules          |                      | - [list]: @jam:module-link                |                  |
| - [list]: @project-info:source glob           |                      | - [list]: @cmake:glob-pattern             |                  |
| - [list]: @project-info:macro                 |                      | - [list]: @cmake:value                    |                  |
| - [list]: @project-info:include               |                      | - [list]: @cmake:value                    |                  |
| - [list]: @project-info:modules               |                      | - [list]: @cmake:link                     |                  |
| - [list]: @project-info:help modules          |                      | - [list]: @cmake:link                     |                  |
| - [list]: @project-info:modules               |                      | - [list]: @cmake:link                     |                  |
| - [list]: @project-info:library               |                      | - [list]: @cmake:value                    |                  |
| - [list]: @modules:source flag                |                      | - [list]: @jam:source-flag                |                  |
| - [list]: @project-info:help                  |                      | - [list]: @cmake:value                    |                  |
| - [list]: @project-info:binary                |                      | - [list]: @cmake:value                    |                  |
| - [list]: @project-info:sidecar               |                      | - [list]: @cmake:mac                      |                  |
| - [list]: @project-info:sidecar               |                      | - [list]: @cmake:win                      |                  |
| - [list]: @project-info:pack                  |                      | - [list]: @cmake:pack-value               |                  |
|                                               |                      | - strip: @cmake:strip                     |                  |
|                                               |                      | - codesign: @cmake:codesign               |                  |
|                                               |                      | - notarize: @cmake:notarize               |                  |
|                                               |                      | - install: @jam:install                   |                  |
|                                               |                      | - postinstall: @cmake:postinstall         |                  |
|                                               |                      | - xattr: @cmake:xattr                     |                  |
|                                               |                      | - verify: @cmake:verify                   |                  |
|                                               |                      | - pkg-staging: @cmake:pkg-staging         |                  |
|                                               |                      | - pkgbuild: @cmake:pkgbuild               |                  |
|                                               |                      | - productbuild: @cmake:productbuild       |                  |
|                                               |                      | - productsign: @cmake:productsign         |                  |
|                                               |                      | - makensis: @cmake:makensis               |                  |
|                                               |                      | - staple: @cmake:staple                   |                  |
|                                               |                      | - module-libraries: @jam:module-libraries |                  |
| - [list]: @modules:library                    |                      | - [list]: @jam:module-library             |                  |
|                                               |                      | - console-app: @jam:console-app           |                  |
|                                               |                      | - app-header: @jam:framework-header       |                  |
|                                               |                      | - target: ${PROJECT_NAME}                 |                  |
| - [list]: @project-info:modules               |                      | - [list]: @cmake:link                     |                  |
|                                               |                      | - help-frames: @jam:help-frames           |                  |
|                                               |                      | - help-header: @jam:framework-header      |                  |
|                                               |                      | - target: ${PROJECT_NAME}_HelpFrames      |                  |
| - [list]: @project-info:modules               |                      | - [list]: @cmake:link                     |                  |
| - [list]: @project-info:help modules          |                      | - [list]: @cmake:link                     |                  |
|                                               |                      | - help-binary: @jam:binary-data           |                  |
|                                               |                      | - target: ${PROJECT_NAME}_HelpDocuments   |                  |
|                                               |                      | - namespace: BinaryData                   |                  |
|                                               |                      | - header: BinaryData.h                    |                  |
| > - [list]: @project-info:help binary         |                      | > - [list]: @cmake:value                  |                  |
| > - [list]: @project-info:help binary         |                      | > - [list]: @cmake:value                  |                  |
|                                               |                      |                                           |                  |
|                                               |                      | - app-binary: @jam:binary-data            |                  |
|                                               |                      | - target: ${PROJECT_NAME}_BinaryData      |                  |
|                                               |                      | - namespace: BinaryData                   |                  |
|                                               |                      | - header: BinaryData.h                    |                  |
| > - [list]: @project-info:app binary          |                      | > - [list]: @cmake:value                  |                  |
| > - [list]: @project-info:app binary          |                      | > - [list]: @cmake:value                  |                  |
+-----------------------------------------------+----------------------+-------------------------------------------+------------------+
| - [list]: @project-info:cmake                 |                      | @installer:distribution                   | @Distribution    |
| - [list]: @project-info:project info          |                      |                                           |                  |
+-----------------------------------------------+----------------------+-------------------------------------------+------------------+
| - [list]: @project-info:project info          |                      | @installer:installer                      | @Installer       |
| - [list]: @project-info:cmake                 |                      |                                           |                  |
| - [list]: @signing:signing                    |                      |                                           |                  |
+-----------------------------------------------+----------------------+-------------------------------------------+------------------+
| - [list]: @project-info:cmake                 |                      | @cmake:gh                                 | @Gh              |
| - [list]: @project-info:project info          |                      | - [list]: @cmake:pack-value               |                  |
| - [list]: @project-info:pack:name=folder      |                      |                                           |                  |
+-----------------------------------------------+----------------------+-------------------------------------------+------------------+
| - [list]: @project-info:cmake                 |                      | @cmake:liblldb-bundle                     | @LiblldbBundle   |
+-----------------------------------------------+----------------------+-------------------------------------------+------------------+
| - [list]: @project-info:cmake                 |                      | @installer:[no-banner]release             | @Release         |
| - [list]: @project-info:release notes         |                      | - [list]: @installer:note                 |                  |
+-----------------------------------------------+----------------------+-------------------------------------------+------------------+
| > - [list]: @signing:signing:type=entitlement |                      | @code:[xml]entitlements                   | @Entitlements    |
|                                               |                      | > - [list]: @code:entitlement             |                  |
+-----------------------------------------------+----------------------+-------------------------------------------+------------------+
| > - [list]: @project-info:project info        |                      | @code:namespace                           | @ProjectInfo     |
|                                               |                      | - macro: #pragma once                     |                  |
|                                               |                      | - name: ProjectInfo                       |                  |
|                                               |                      | - [description]: @headers:brief           |                  |
|                                               |                      | > - [list]: @code:constant                |                  |
+-----------------------------------------------+----------------------+-------------------------------------------+------------------+
| - [list]: @identifiers:identifiers            |                      | @code:namespace                           | @Identifiers     |
|                                               |                      | - macro: #pragma once                     |                  |
|                                               |                      | - generated:                              |                  |
|                                               |                      | - name: Id                                |                  |
|                                               |                      | - [description]: @headers:brief           |                  |
|                                               |                      | - [list]: @code:identifier                |                  |
+-----------------------------------------------+----------------------+-------------------------------------------+------------------+
| > - [list]: @identifiers:identifiers          |                      | @source:source                            | @GeneratedSource |
|                                               |                      | - file: Generated.h                       |                  |
| - [list]: @modules:framework                  |                      |                                           |                  |
| - [list]:                                     |                      | @code:namespace                           |                  |
|                                               |                      | - name: Id                                |                  |
|                                               |                      | > - [list]: @code:identifier-definition   |                  |
+-----------------------------------------------+----------------------+-------------------------------------------+------------------+
| - [list]: @binaryFiles:files                  |                      | @code:namespace                           | @GeneratedSource |
|                                               |                      | - name: files                             |                  |
|                                               |                      | - [list]: @code:identifier-definition     |                  |
+-----------------------------------------------+----------------------+-------------------------------------------+------------------+
| - [list]: @binaryFiles:files                  |                      | @code:namespace                           | @Files           |
|                                               |                      | - macro: #pragma once                     |                  |
|                                               |                      | - name: files                             |                  |
|                                               |                      | - [description]: @headers:brief           |                  |
|                                               |                      | - [list]: @code:identifier                |                  |
+-----------------------------------------------+----------------------+-------------------------------------------+------------------+
| > - [list]: @text:diagnostics                 |                      | @code:namespace                           | @Text            |
|                                               |                      | - macro: #pragma once                     |                  |
|                                               |                      | - name: text                              |                  |
|                                               |                      | - [description]: @headers:brief           |                  |
|                                               |                      |                                           |                  |
|                                               |                      | @code:struct                              |                  |
|                                               |                      | - name: Diagnostics                       |                  |
|                                               |                      | > - [list]: @code:char                    |                  |
+-----------------------------------------------+----------------------+-------------------------------------------+------------------+
| > - [list]: @text:tokens                      |                      | @code:namespace                           | @Text            |
|                                               |                      | - macro: #pragma once                     |                  |
|                                               |                      | - name: text                              |                  |
|                                               |                      | - [description]: @headers:brief           |                  |
|                                               |                      |                                           |                  |
|                                               |                      | @code:struct                              |                  |
|                                               |                      | - name: Tokens                            |                  |
|                                               |                      | > - [list]: @code:constant                |                  |
+-----------------------------------------------+----------------------+-------------------------------------------+------------------+

## output index

+---------------------------------------+-----------+-------------------------+------------+
| list                                  | separator | structure               | file       |
+=======================================+===========+=========================+============+
| - [list]: @headers:file=ProjectInfo.h |           | @code:line              | @Generated |
|                                       |           | - macro: #pragma once   |            |
|                                       |           |                         |            |
|                                       |           | - [list]: @code:include |            |
+---------------------------------------+-----------+-------------------------+------------+
| - [list]: @headers:file=Identifiers.h |           | @code:line              | @Generated |
|                                       |           | - macro: #pragma once   |            |
|                                       |           |                         |            |
|                                       |           | - [list]: @code:include |            |
+---------------------------------------+-----------+-------------------------+------------+
| - [list]: @headers:file=Text.h        |           | @code:line              | @Generated |
|                                       |           | - macro: #pragma once   |            |
|                                       |           |                         |            |
|                                       |           | - [list]: @code:include |            |
+---------------------------------------+-----------+-------------------------+------------+
| - [list]: @headers:file=Files.h       |           | @code:line              | @Generated |
|                                       |           | - macro: #pragma once   |            |
|                                       |           |                         |            |
|                                       |           | - [list]: @code:include |            |
+---------------------------------------+-----------+-------------------------+------------+
