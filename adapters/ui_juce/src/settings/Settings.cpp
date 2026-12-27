#include "ms/ui_juce/settings/Settings.h"

#include "monitor/Panel.h"

#include "ms/storage/ProjectCodec.h"
#include "ms/ui_juce/render/Render.h"

#include <optional>
#include <vector>

namespace ms::ui_juce {
namespace {

// Bundled components and their notices (docs/LICENSING.md §3; Catch2 is test-only, not shipped;
// the two OFL fonts are ADR-20; the JUCE-bundled libraries at the end are the ones found in the
// iOS Release binary, texts copied from external/JUCE/modules; "(c)" for the copyright sign, libpng
// v2 licence only).
constexpr const char* kLicences =
    "MidiSurface\n"
    "Copyright the MidiSurface authors. Licensed under the Apache License, Version 2.0.\n"
    "\n"
    "JUCE\n"
    "Copyright (c) Raw Material Software Limited.\n"
    "Used under the JUCE 9 End User Licence Agreement (https://juce.com/legal/juce-9-licence/).\n"
    "\n"
    "nlohmann/json\n"
    "MIT License\n"
    "\n"
    "Copyright (c) 2013-2025 Niels Lohmann\n"
    "\n"
    "Permission is hereby granted, free of charge, to any person obtaining a copy\n"
    "of this software and associated documentation files (the \"Software\"), to deal\n"
    "in the Software without restriction, including without limitation the rights\n"
    "to use, copy, modify, merge, publish, distribute, sublicense, and/or sell\n"
    "copies of the Software, and to permit persons to whom the Software is\n"
    "furnished to do so, subject to the following conditions:\n"
    "\n"
    "The above copyright notice and this permission notice shall be included in all\n"
    "copies or substantial portions of the Software.\n"
    "\n"
    "THE SOFTWARE IS PROVIDED \"AS IS\", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR\n"
    "IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,\n"
    "FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE\n"
    "AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER\n"
    "LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,\n"
    "OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE\n"
    "SOFTWARE.\n"
    "\n"
    "Ableton Live volume curve data (gain-stage, github.com/2slabs/gain-stage)\n"
    "MIT License\n"
    "\n"
    "Copyright (c) 2026 2SLABS, LLC\n"
    "\n"
    "Permission is hereby granted, free of charge, to any person obtaining a copy\n"
    "of this software and associated documentation files (the \"Software\"), to deal\n"
    "in the Software without restriction, including without limitation the rights\n"
    "to use, copy, modify, merge, publish, distribute, sublicense, and/or sell\n"
    "copies of the Software, and to permit persons to whom the Software is\n"
    "furnished to do so, subject to the following conditions:\n"
    "\n"
    "The above copyright notice and this permission notice shall be included in all\n"
    "copies or substantial portions of the Software.\n"
    "\n"
    "THE SOFTWARE IS PROVIDED \"AS IS\", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR\n"
    "IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,\n"
    "FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE\n"
    "AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER\n"
    "LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,\n"
    "OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE\n"
    "SOFTWARE.\n"
    "\n"
    "Barlow Semi Condensed (fonts)\n"
    "Copyright 2017 The Barlow Project Authors (https://github.com/jpt/barlow)\n"
    "\n"
    "JetBrains Mono (fonts)\n"
    "Copyright 2020 The JetBrains Mono Project Authors "
    "(https://github.com/JetBrains/JetBrainsMono)\n"
    "\n"
    "Both fonts are licensed under the SIL Open Font License, Version 1.1:\n"
    "\n"
    "This Font Software is licensed under the SIL Open Font License, Version 1.1.\n"
    "This license is copied below, and is also available with a FAQ at:\n"
    "https://scripts.sil.org/OFL\n"
    "\n"
    "\n"
    "-----------------------------------------------------------\n"
    "SIL OPEN FONT LICENSE Version 1.1 - 26 February 2007\n"
    "-----------------------------------------------------------\n"
    "\n"
    "PREAMBLE\n"
    "The goals of the Open Font License (OFL) are to stimulate worldwide\n"
    "development of collaborative font projects, to support the font creation\n"
    "efforts of academic and linguistic communities, and to provide a free and\n"
    "open framework in which fonts may be shared and improved in partnership\n"
    "with others.\n"
    "\n"
    "The OFL allows the licensed fonts to be used, studied, modified and\n"
    "redistributed freely as long as they are not sold by themselves. The\n"
    "fonts, including any derivative works, can be bundled, embedded, \n"
    "redistributed and/or sold with any software provided that any reserved\n"
    "names are not used by derivative works. The fonts and derivatives,\n"
    "however, cannot be released under any other type of license. The\n"
    "requirement for fonts to remain under this license does not apply\n"
    "to any document created using the fonts or their derivatives.\n"
    "\n"
    "DEFINITIONS\n"
    "\"Font Software\" refers to the set of files released by the Copyright\n"
    "Holder(s) under this license and clearly marked as such. This may\n"
    "include source files, build scripts and documentation.\n"
    "\n"
    "\"Reserved Font Name\" refers to any names specified as such after the\n"
    "copyright statement(s).\n"
    "\n"
    "\"Original Version\" refers to the collection of Font Software components as\n"
    "distributed by the Copyright Holder(s).\n"
    "\n"
    "\"Modified Version\" refers to any derivative made by adding to, deleting,\n"
    "or substituting -- in part or in whole -- any of the components of the\n"
    "Original Version, by changing formats or by porting the Font Software to a\n"
    "new environment.\n"
    "\n"
    "\"Author\" refers to any designer, engineer, programmer, technical\n"
    "writer or other person who contributed to the Font Software.\n"
    "\n"
    "PERMISSION & CONDITIONS\n"
    "Permission is hereby granted, free of charge, to any person obtaining\n"
    "a copy of the Font Software, to use, study, copy, merge, embed, modify,\n"
    "redistribute, and sell modified and unmodified copies of the Font\n"
    "Software, subject to the following conditions:\n"
    "\n"
    "1) Neither the Font Software nor any of its individual components,\n"
    "in Original or Modified Versions, may be sold by itself.\n"
    "\n"
    "2) Original or Modified Versions of the Font Software may be bundled,\n"
    "redistributed and/or sold with any software, provided that each copy\n"
    "contains the above copyright notice and this license. These can be\n"
    "included either as stand-alone text files, human-readable headers or\n"
    "in the appropriate machine-readable metadata fields within text or\n"
    "binary files as long as those fields can be easily viewed by the user.\n"
    "\n"
    "3) No Modified Version of the Font Software may use the Reserved Font\n"
    "Name(s) unless explicit written permission is granted by the corresponding\n"
    "Copyright Holder. This restriction only applies to the primary font name as\n"
    "presented to the users.\n"
    "\n"
    "4) The name(s) of the Copyright Holder(s) or the Author(s) of the Font\n"
    "Software shall not be used to promote, endorse or advertise any\n"
    "Modified Version, except to acknowledge the contribution(s) of the\n"
    "Copyright Holder(s) and the Author(s) or with their explicit written\n"
    "permission.\n"
    "\n"
    "5) The Font Software, modified or unmodified, in part or in whole,\n"
    "must be distributed entirely under this license, and must not be\n"
    "distributed under any other license. The requirement for fonts to\n"
    "remain under this license does not apply to any document created\n"
    "using the Font Software.\n"
    "\n"
    "TERMINATION\n"
    "This license becomes null and void if any of the above conditions are\n"
    "not met.\n"
    "\n"
    "DISCLAIMER\n"
    "THE FONT SOFTWARE IS PROVIDED \"AS IS\", WITHOUT WARRANTY OF ANY KIND,\n"
    "EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO ANY WARRANTIES OF\n"
    "MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT\n"
    "OF COPYRIGHT, PATENT, TRADEMARK, OR OTHER RIGHT. IN NO EVENT SHALL THE\n"
    "COPYRIGHT HOLDER BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY,\n"
    "INCLUDING ANY GENERAL, SPECIAL, INDIRECT, INCIDENTAL, OR CONSEQUENTIAL\n"
    "DAMAGES, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING\n"
    "FROM, OUT OF THE USE OR INABILITY TO USE THE FONT SOFTWARE OR FROM\n"
    "OTHER DEALINGS IN THE FONT SOFTWARE.\n"
    "\n"
    "JUCE-bundled third-party components (libwebp, HarfBuzz, SheenBidi, LunaSVG, PlutoVG, IJG "
    "JPEG, libpng, zlib).\n"
    "Their licences, copied from the JUCE 9.0.7 source tree:\n"
    "\n"
    "libwebp (BSD-3-Clause)\n"
    "Copyright (c) 2010, Google Inc. All rights reserved.\n"
    "\n"
    "Redistribution and use in source and binary forms, with or without\n"
    "modification, are permitted provided that the following conditions are\n"
    "met:\n"
    "\n"
    "  * Redistributions of source code must retain the above copyright\n"
    "    notice, this list of conditions and the following disclaimer.\n"
    "\n"
    "  * Redistributions in binary form must reproduce the above copyright\n"
    "    notice, this list of conditions and the following disclaimer in\n"
    "    the documentation and/or other materials provided with the\n"
    "    distribution.\n"
    "\n"
    "  * Neither the name of Google nor the names of its contributors may\n"
    "    be used to endorse or promote products derived from this software\n"
    "    without specific prior written permission.\n"
    "\n"
    "THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS\n"
    "\"AS IS\" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT\n"
    "LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR\n"
    "A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT\n"
    "HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,\n"
    "SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT\n"
    "LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,\n"
    "DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY\n"
    "THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT\n"
    "(INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE\n"
    "OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.\n"
    "\n"
    "HarfBuzz (Old MIT)\n"
    "HarfBuzz is licensed under the so-called \"Old MIT\" license.  Details follow.\n"
    "For parts of HarfBuzz that are licensed under different licenses see individual\n"
    "files names COPYING in subdirectories where applicable.\n"
    "\n"
    "Copyright (c) 2010-2022  Google, Inc.\n"
    "Copyright (c) 2015-2020  Ebrahim Byagowi\n"
    "Copyright (c) 2019,2020  Facebook, Inc.\n"
    "Copyright (c) 2012,2015  Mozilla Foundation\n"
    "Copyright (c) 2011  Codethink Limited\n"
    "Copyright (c) 2008,2010  Nokia Corporation and/or its subsidiary(-ies)\n"
    "Copyright (c) 2009  Keith Stribley\n"
    "Copyright (c) 2011  Martin Hosken and SIL International\n"
    "Copyright (c) 2007  Chris Wilson\n"
    "Copyright (c) 2005,2006,2020,2021,2022,2023  Behdad Esfahbod\n"
    "Copyright (c) 2004,2007,2008,2009,2010,2013,2021,2022,2023  Red Hat, Inc.\n"
    "Copyright (c) 1998-2005  David Turner and Werner Lemberg\n"
    "Copyright (c) 2016  Igalia S.L.\n"
    "Copyright (c) 2022  Matthias Clasen\n"
    "Copyright (c) 2018,2021  Khaled Hosny\n"
    "Copyright (c) 2018,2019,2020  Adobe, Inc\n"
    "Copyright (c) 2013-2015  Alexei Podtelezhnikov\n"
    "\n"
    "For full copyright notices consult the individual files in the package.\n"
    "\n"
    "\n"
    "Permission is hereby granted, without written agreement and without\n"
    "license or royalty fees, to use, copy, modify, and distribute this\n"
    "software and its documentation for any purpose, provided that the\n"
    "above copyright notice and the following two paragraphs appear in\n"
    "all copies of this software.\n"
    "\n"
    "IN NO EVENT SHALL THE COPYRIGHT HOLDER BE LIABLE TO ANY PARTY FOR\n"
    "DIRECT, INDIRECT, SPECIAL, INCIDENTAL, OR CONSEQUENTIAL DAMAGES\n"
    "ARISING OUT OF THE USE OF THIS SOFTWARE AND ITS DOCUMENTATION, EVEN\n"
    "IF THE COPYRIGHT HOLDER HAS BEEN ADVISED OF THE POSSIBILITY OF SUCH\n"
    "DAMAGE.\n"
    "\n"
    "THE COPYRIGHT HOLDER SPECIFICALLY DISCLAIMS ANY WARRANTIES, INCLUDING,\n"
    "BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND\n"
    "FITNESS FOR A PARTICULAR PURPOSE.  THE SOFTWARE PROVIDED HEREUNDER IS\n"
    "ON AN \"AS IS\" BASIS, AND THE COPYRIGHT HOLDER HAS NO OBLIGATION TO\n"
    "PROVIDE MAINTENANCE, SUPPORT, UPDATES, ENHANCEMENTS, OR MODIFICATIONS.\n"
    "\n"
    "SheenBidi (Apache-2.0)\n"
    "\n"
    "                                 Apache License\n"
    "                           Version 2.0, January 2004\n"
    "                        http://www.apache.org/licenses/\n"
    "\n"
    "   TERMS AND CONDITIONS FOR USE, REPRODUCTION, AND DISTRIBUTION\n"
    "\n"
    "   1. Definitions.\n"
    "\n"
    "      \"License\" shall mean the terms and conditions for use, reproduction,\n"
    "      and distribution as defined by Sections 1 through 9 of this document.\n"
    "\n"
    "      \"Licensor\" shall mean the copyright owner or entity authorized by\n"
    "      the copyright owner that is granting the License.\n"
    "\n"
    "      \"Legal Entity\" shall mean the union of the acting entity and all\n"
    "      other entities that control, are controlled by, or are under common\n"
    "      control with that entity. For the purposes of this definition,\n"
    "      \"control\" means (i) the power, direct or indirect, to cause the\n"
    "      direction or management of such entity, whether by contract or\n"
    "      otherwise, or (ii) ownership of fifty percent (50%) or more of the\n"
    "      outstanding shares, or (iii) beneficial ownership of such entity.\n"
    "\n"
    "      \"You\" (or \"Your\") shall mean an individual or Legal Entity\n"
    "      exercising permissions granted by this License.\n"
    "\n"
    "      \"Source\" form shall mean the preferred form for making modifications,\n"
    "      including but not limited to software source code, documentation\n"
    "      source, and configuration files.\n"
    "\n"
    "      \"Object\" form shall mean any form resulting from mechanical\n"
    "      transformation or translation of a Source form, including but\n"
    "      not limited to compiled object code, generated documentation,\n"
    "      and conversions to other media types.\n"
    "\n"
    "      \"Work\" shall mean the work of authorship, whether in Source or\n"
    "      Object form, made available under the License, as indicated by a\n"
    "      copyright notice that is included in or attached to the work\n"
    "      (an example is provided in the Appendix below).\n"
    "\n"
    "      \"Derivative Works\" shall mean any work, whether in Source or Object\n"
    "      form, that is based on (or derived from) the Work and for which the\n"
    "      editorial revisions, annotations, elaborations, or other modifications\n"
    "      represent, as a whole, an original work of authorship. For the purposes\n"
    "      of this License, Derivative Works shall not include works that remain\n"
    "      separable from, or merely link (or bind by name) to the interfaces of,\n"
    "      the Work and Derivative Works thereof.\n"
    "\n"
    "      \"Contribution\" shall mean any work of authorship, including\n"
    "      the original version of the Work and any modifications or additions\n"
    "      to that Work or Derivative Works thereof, that is intentionally\n"
    "      submitted to Licensor for inclusion in the Work by the copyright owner\n"
    "      or by an individual or Legal Entity authorized to submit on behalf of\n"
    "      the copyright owner. For the purposes of this definition, \"submitted\"\n"
    "      means any form of electronic, verbal, or written communication sent\n"
    "      to the Licensor or its representatives, including but not limited to\n"
    "      communication on electronic mailing lists, source code control systems,\n"
    "      and issue tracking systems that are managed by, or on behalf of, the\n"
    "      Licensor for the purpose of discussing and improving the Work, but\n"
    "      excluding communication that is conspicuously marked or otherwise\n"
    "      designated in writing by the copyright owner as \"Not a Contribution.\"\n"
    "\n"
    "      \"Contributor\" shall mean Licensor and any individual or Legal Entity\n"
    "      on behalf of whom a Contribution has been received by Licensor and\n"
    "      subsequently incorporated within the Work.\n"
    "\n"
    "   2. Grant of Copyright License. Subject to the terms and conditions of\n"
    "      this License, each Contributor hereby grants to You a perpetual,\n"
    "      worldwide, non-exclusive, no-charge, royalty-free, irrevocable\n"
    "      copyright license to reproduce, prepare Derivative Works of,\n"
    "      publicly display, publicly perform, sublicense, and distribute the\n"
    "      Work and such Derivative Works in Source or Object form.\n"
    "\n"
    "   3. Grant of Patent License. Subject to the terms and conditions of\n"
    "      this License, each Contributor hereby grants to You a perpetual,\n"
    "      worldwide, non-exclusive, no-charge, royalty-free, irrevocable\n"
    "      (except as stated in this section) patent license to make, have made,\n"
    "      use, offer to sell, sell, import, and otherwise transfer the Work,\n"
    "      where such license applies only to those patent claims licensable\n"
    "      by such Contributor that are necessarily infringed by their\n"
    "      Contribution(s) alone or by combination of their Contribution(s)\n"
    "      with the Work to which such Contribution(s) was submitted. If You\n"
    "      institute patent litigation against any entity (including a\n"
    "      cross-claim or counterclaim in a lawsuit) alleging that the Work\n"
    "      or a Contribution incorporated within the Work constitutes direct\n"
    "      or contributory patent infringement, then any patent licenses\n"
    "      granted to You under this License for that Work shall terminate\n"
    "      as of the date such litigation is filed.\n"
    "\n"
    "   4. Redistribution. You may reproduce and distribute copies of the\n"
    "      Work or Derivative Works thereof in any medium, with or without\n"
    "      modifications, and in Source or Object form, provided that You\n"
    "      meet the following conditions:\n"
    "\n"
    "      (a) You must give any other recipients of the Work or\n"
    "          Derivative Works a copy of this License; and\n"
    "\n"
    "      (b) You must cause any modified files to carry prominent notices\n"
    "          stating that You changed the files; and\n"
    "\n"
    "      (c) You must retain, in the Source form of any Derivative Works\n"
    "          that You distribute, all copyright, patent, trademark, and\n"
    "          attribution notices from the Source form of the Work,\n"
    "          excluding those notices that do not pertain to any part of\n"
    "          the Derivative Works; and\n"
    "\n"
    "      (d) If the Work includes a \"NOTICE\" text file as part of its\n"
    "          distribution, then any Derivative Works that You distribute must\n"
    "          include a readable copy of the attribution notices contained\n"
    "          within such NOTICE file, excluding those notices that do not\n"
    "          pertain to any part of the Derivative Works, in at least one\n"
    "          of the following places: within a NOTICE text file distributed\n"
    "          as part of the Derivative Works; within the Source form or\n"
    "          documentation, if provided along with the Derivative Works; or,\n"
    "          within a display generated by the Derivative Works, if and\n"
    "          wherever such third-party notices normally appear. The contents\n"
    "          of the NOTICE file are for informational purposes only and\n"
    "          do not modify the License. You may add Your own attribution\n"
    "          notices within Derivative Works that You distribute, alongside\n"
    "          or as an addendum to the NOTICE text from the Work, provided\n"
    "          that such additional attribution notices cannot be construed\n"
    "          as modifying the License.\n"
    "\n"
    "      You may add Your own copyright statement to Your modifications and\n"
    "      may provide additional or different license terms and conditions\n"
    "      for use, reproduction, or distribution of Your modifications, or\n"
    "      for any such Derivative Works as a whole, provided Your use,\n"
    "      reproduction, and distribution of the Work otherwise complies with\n"
    "      the conditions stated in this License.\n"
    "\n"
    "   5. Submission of Contributions. Unless You explicitly state otherwise,\n"
    "      any Contribution intentionally submitted for inclusion in the Work\n"
    "      by You to the Licensor shall be under the terms and conditions of\n"
    "      this License, without any additional terms or conditions.\n"
    "      Notwithstanding the above, nothing herein shall supersede or modify\n"
    "      the terms of any separate license agreement you may have executed\n"
    "      with Licensor regarding such Contributions.\n"
    "\n"
    "   6. Trademarks. This License does not grant permission to use the trade\n"
    "      names, trademarks, service marks, or product names of the Licensor,\n"
    "      except as required for reasonable and customary use in describing the\n"
    "      origin of the Work and reproducing the content of the NOTICE file.\n"
    "\n"
    "   7. Disclaimer of Warranty. Unless required by applicable law or\n"
    "      agreed to in writing, Licensor provides the Work (and each\n"
    "      Contributor provides its Contributions) on an \"AS IS\" BASIS,\n"
    "      WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or\n"
    "      implied, including, without limitation, any warranties or conditions\n"
    "      of TITLE, NON-INFRINGEMENT, MERCHANTABILITY, or FITNESS FOR A\n"
    "      PARTICULAR PURPOSE. You are solely responsible for determining the\n"
    "      appropriateness of using or redistributing the Work and assume any\n"
    "      risks associated with Your exercise of permissions under this License.\n"
    "\n"
    "   8. Limitation of Liability. In no event and under no legal theory,\n"
    "      whether in tort (including negligence), contract, or otherwise,\n"
    "      unless required by applicable law (such as deliberate and grossly\n"
    "      negligent acts) or agreed to in writing, shall any Contributor be\n"
    "      liable to You for damages, including any direct, indirect, special,\n"
    "      incidental, or consequential damages of any character arising as a\n"
    "      result of this License or out of the use or inability to use the\n"
    "      Work (including but not limited to damages for loss of goodwill,\n"
    "      work stoppage, computer failure or malfunction, or any and all\n"
    "      other commercial damages or losses), even if such Contributor\n"
    "      has been advised of the possibility of such damages.\n"
    "\n"
    "   9. Accepting Warranty or Additional Liability. While redistributing\n"
    "      the Work or Derivative Works thereof, You may choose to offer,\n"
    "      and charge a fee for, acceptance of support, warranty, indemnity,\n"
    "      or other liability obligations and/or rights consistent with this\n"
    "      License. However, in accepting such obligations, You may act only\n"
    "      on Your own behalf and on Your sole responsibility, not on behalf\n"
    "      of any other Contributor, and only if You agree to indemnify,\n"
    "      defend, and hold each Contributor harmless for any liability\n"
    "      incurred by, or claims asserted against, such Contributor by reason\n"
    "      of your accepting any such warranty or additional liability.\n"
    "\n"
    "   END OF TERMS AND CONDITIONS\n"
    "\n"
    "   APPENDIX: How to apply the Apache License to your work.\n"
    "\n"
    "      To apply the Apache License to your work, attach the following\n"
    "      boilerplate notice, with the fields enclosed by brackets \"[]\"\n"
    "      replaced with your own identifying information. (Don't include\n"
    "      the brackets!)  The text should be enclosed in the appropriate\n"
    "      comment syntax for the file format. We also recommend that a\n"
    "      file or class name and description of purpose be included on the\n"
    "      same \"printed page\" as the copyright notice for easier\n"
    "      identification within third-party archives.\n"
    "\n"
    "   Copyright [yyyy] [name of copyright owner]\n"
    "\n"
    "   Licensed under the Apache License, Version 2.0 (the \"License\");\n"
    "   you may not use this file except in compliance with the License.\n"
    "   You may obtain a copy of the License at\n"
    "\n"
    "       http://www.apache.org/licenses/LICENSE-2.0\n"
    "\n"
    "   Unless required by applicable law or agreed to in writing, software\n"
    "   distributed under the License is distributed on an \"AS IS\" BASIS,\n"
    "   WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.\n"
    "   See the License for the specific language governing permissions and\n"
    "   limitations under the License.\n"
    "\n"
    "LunaSVG (MIT)\n"
    "MIT License\n"
    "\n"
    "Copyright (c) 2020-2025 Samuel Ugochukwu <sammycageagle@gmail.com>\n"
    "\n"
    "Permission is hereby granted, free of charge, to any person obtaining a copy\n"
    "of this software and associated documentation files (the \"Software\"), to deal\n"
    "in the Software without restriction, including without limitation the rights\n"
    "to use, copy, modify, merge, publish, distribute, sublicense, and/or sell\n"
    "copies of the Software, and to permit persons to whom the Software is\n"
    "furnished to do so, subject to the following conditions:\n"
    "\n"
    "The above copyright notice and this permission notice shall be included in all\n"
    "copies or substantial portions of the Software.\n"
    "\n"
    "THE SOFTWARE IS PROVIDED \"AS IS\", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR\n"
    "IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,\n"
    "FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE\n"
    "AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER\n"
    "LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,\n"
    "OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE\n"
    "SOFTWARE.\n"
    "\n"
    "PlutoVG (MIT)\n"
    "MIT License\n"
    "\n"
    "Copyright (c) 2020-2025 Samuel Ugochukwu <sammycageagle@gmail.com>\n"
    "\n"
    "Permission is hereby granted, free of charge, to any person obtaining a copy\n"
    "of this software and associated documentation files (the \"Software\"), to deal\n"
    "in the Software without restriction, including without limitation the rights\n"
    "to use, copy, modify, merge, publish, distribute, sublicense, and/or sell\n"
    "copies of the Software, and to permit persons to whom the Software is\n"
    "furnished to do so, subject to the following conditions:\n"
    "\n"
    "The above copyright notice and this permission notice shall be included in all\n"
    "copies or substantial portions of the Software.\n"
    "\n"
    "THE SOFTWARE IS PROVIDED \"AS IS\", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR\n"
    "IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,\n"
    "FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE\n"
    "AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER\n"
    "LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,\n"
    "OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE\n"
    "SOFTWARE.\n"
    "\n"
    "libjpeg, Independent JPEG Group (IJG licence)\n"
    "This software is based in part on the work of the Independent JPEG Group.\n"
    "LEGAL ISSUES\n"
    "============\n"
    "\n"
    "In plain English:\n"
    "\n"
    "1. We don't promise that this software works.  (But if you find any bugs,\n"
    "   please let us know!)\n"
    "2. You can use this software for whatever you want.  You don't have to pay us.\n"
    "3. You may not pretend that you wrote this software.  If you use it in a\n"
    "   program, you must acknowledge somewhere in your documentation that\n"
    "   you've used the IJG code.\n"
    "\n"
    "In legalese:\n"
    "\n"
    "The authors make NO WARRANTY or representation, either express or implied,\n"
    "with respect to this software, its quality, accuracy, merchantability, or\n"
    "fitness for a particular purpose.  This software is provided \"AS IS\", and you,\n"
    "its user, assume the entire risk as to its quality and accuracy.\n"
    "\n"
    "This software is copyright (C) 1991-2026, Thomas G. Lane, Guido Vollbeding.\n"
    "All Rights Reserved except as specified below.\n"
    "\n"
    "Permission is hereby granted to use, copy, modify, and distribute this\n"
    "software (or portions thereof) for any purpose, without fee, subject to these\n"
    "conditions:\n"
    "(1) If any part of the source code for this software is distributed, then this\n"
    "README file must be included, with this copyright and no-warranty notice\n"
    "unaltered; and any additions, deletions, or changes to the original files\n"
    "must be clearly indicated in accompanying documentation.\n"
    "(2) If only executable code is distributed, then the accompanying\n"
    "documentation must state that \"this software is based in part on the work of\n"
    "the Independent JPEG Group\".\n"
    "(3) Permission for use of this software is granted only if the user accepts\n"
    "full responsibility for any undesirable consequences; the authors accept\n"
    "NO LIABILITY for damages of any kind.\n"
    "\n"
    "These conditions apply to any software derived from or based on the IJG code,\n"
    "not just to the unmodified library.  If you use our work, you ought to\n"
    "acknowledge us.\n"
    "\n"
    "Permission is NOT granted for the use of any IJG author's name or company name\n"
    "in advertising or publicity relating to this software or products derived from\n"
    "it.  This software may be referred to only as \"the Independent JPEG Group's\n"
    "software\".\n"
    "\n"
    "We specifically permit and encourage the use of this software as the basis of\n"
    "commercial products, provided that all warranty or liability claims are\n"
    "assumed by the product vendor.\n"
    "\n"
    "\n"
    "The Unix configuration script \"configure\" was produced with GNU Autoconf.\n"
    "It is copyright by the Free Software Foundation but is freely distributable.\n"
    "The same holds for its supporting scripts (config.guess, config.sub,\n"
    "ltmain.sh).  Another support script, install-sh, is copyright by X Consortium\n"
    "but is also freely distributable.\n"
    "\n"
    "\n"
    "\n"
    "libpng\n"
    "COPYRIGHT NOTICE, DISCLAIMER, and LICENSE\n"
    "=========================================\n"
    "\n"
    "PNG Reference Library License version 2\n"
    "---------------------------------------\n"
    "\n"
    " * Copyright (c) 1995-2026 The PNG Reference Library Authors.\n"
    " * Copyright (c) 2018-2026 Cosmin Truta.\n"
    " * Copyright (c) 2000-2002, 2004, 2006-2018 Glenn Randers-Pehrson.\n"
    " * Copyright (c) 1996-1997 Andreas Dilger.\n"
    " * Copyright (c) 1995-1996 Guy Eric Schalnat, Group 42, Inc.\n"
    "\n"
    "The software is supplied \"as is\", without warranty of any kind,\n"
    "express or implied, including, without limitation, the warranties\n"
    "of merchantability, fitness for a particular purpose, title, and\n"
    "non-infringement.  In no event shall the Copyright owners, or\n"
    "anyone distributing the software, be liable for any damages or\n"
    "other liability, whether in contract, tort or otherwise, arising\n"
    "from, out of, or in connection with the software, or the use or\n"
    "other dealings in the software, even if advised of the possibility\n"
    "of such damage.\n"
    "\n"
    "Permission is hereby granted to use, copy, modify, and distribute\n"
    "this software, or portions hereof, for any purpose, without fee,\n"
    "subject to the following restrictions:\n"
    "\n"
    " 1. The origin of this software must not be misrepresented; you\n"
    "    must not claim that you wrote the original software.  If you\n"
    "    use this software in a product, an acknowledgment in the product\n"
    "    documentation would be appreciated, but is not required.\n"
    "\n"
    " 2. Altered source versions must be plainly marked as such, and must\n"
    "    not be misrepresented as being the original software.\n"
    "\n"
    " 3. This Copyright notice may not be removed or altered from any\n"
    "    source or altered source distribution.\n"
    "\n"
    "\n"
    "\n"
    "zlib\n"
    "Copyright notice:\n"
    "\n"
    " (C) 1995-2026 Jean-loup Gailly and Mark Adler\n"
    "\n"
    "  This software is provided 'as-is', without any express or implied\n"
    "  warranty.  In no event will the authors be held liable for any damages\n"
    "  arising from the use of this software.\n"
    "\n"
    "  Permission is granted to anyone to use this software for any purpose,\n"
    "  including commercial applications, and to alter it and redistribute it\n"
    "  freely, subject to the following restrictions:\n"
    "\n"
    "  1. The origin of this software must not be misrepresented; you must not\n"
    "     claim that you wrote the original software. If you use this software\n"
    "     in a product, an acknowledgment in the product documentation would be\n"
    "     appreciated but is not required.\n"
    "  2. Altered source versions must be plainly marked as such, and must not be\n"
    "     misrepresented as being the original software.\n"
    "  3. This notice may not be removed or altered from any source distribution.\n"
    "\n"
    "  Jean-loup Gailly        Mark Adler\n"
    "  jloup@gzip.org          madler@alumni.caltech.edu\n"
    "\n";

// Settings panel (UI_UX_SPEC §9.3, UX-SET-01, -02): default endpoint menus written immediately,
// About, and the licences page it pushes (Back returns).
class SettingsView final : public juce::Component {
public:
    explicit SettingsView(const UiDeps& deps)
        : facade_(deps.facade), theme_(deps.theme), hosted_(deps.hosted) {
        const auto secondary = toColour(theme_.colour("color.text.secondary"));
        for (auto* l : {&endpointsHeader_, &aboutHeader_, &inLabel_, &outLabel_, &about_,
                        &performanceHeader_, &tempoLabel_, &tempoValue_, &notShared_}) {
            l->setColour(juce::Label::textColourId, secondary);
            addAndMakeVisible(*l);
        }
        about_.setColour(juce::Label::textColourId, toColour(theme_.colour("color.text.primary")));
        endpointsHeader_.setText("DEFAULT MIDI ENDPOINTS (for projects not yet mapped here)",
                                 juce::dontSendNotification);
        performanceHeader_.setText("PERFORMANCE", juce::dontSendNotification);
        tempoLabel_.setText("Repeat tempo", juce::dontSendNotification);
        tempoValue_.setJustificationType(juce::Justification::centred);
        haptics_.setButtonText("Haptic feedback");
        haptics_.setToggleState(facade_.hapticsEnabled(), juce::dontSendNotification);
        haptics_.onClick = [this] { facade_.setHapticsEnabled(haptics_.getToggleState()); };
        tempoDown_.setRepeatSpeed(400, 60);
        tempoUp_.setRepeatSpeed(400, 60);
        tempoDown_.onClick = [this] { facade_.setRepeatTempo(facade_.repeatTempo() - 1); };
        tempoUp_.onClick = [this] { facade_.setRepeatTempo(facade_.repeatTempo() + 1); };
        addChildComponent(haptics_);
        haptics_.setVisible(facade_.hapticsAvailable());  // shown only where the device has it
        addAndMakeVisible(tempoDown_);
        addAndMakeVisible(tempoUp_);
        aboutHeader_.setText("ABOUT", juce::dontSendNotification);
        inLabel_.setText("Input", juce::dontSendNotification);
        outLabel_.setText("Output", juce::dontSendNotification);
        juce::String version;
        if (auto* app = juce::JUCEApplication::getInstance()) {
            version = app->getApplicationVersion();
        }
        notShared_.setText(deps.hosted && !deps.libraryShared ? "Library not shared with the app"
                                                              : "",
                           juce::dontSendNotification);
        about_.setText("MidiSurface " + version +
                           juce::String::fromUTF8(" \u00b7 project format ") +
                           juce::String(storage::kCurrentSchemaVersion),
                       juce::dontSendNotification);
        addAndMakeVisible(inBox_);
        addAndMakeVisible(outBox_);
        addAndMakeVisible(licencesButton_);
        addChildComponent(back_);
        addChildComponent(licences_);
        inBox_.onChange = [this] { choose(); };
        outBox_.onChange = [this] { choose(); };
        licencesButton_.onClick = [this] { showLicences(true); };
        back_.onClick = [this] { showLicences(false); };
        licences_.setMultiLine(true);
        licences_.setReadOnly(true);
        licences_.setScrollbarsShown(true);
        licences_.setText(kLicences, false);
        showEndpoints();
        refresh();
        conn_ = facade_.changed.connect([this] {
            if (!inBox_.isPopupActive() && !outBox_.isPopupActive()) {
                refresh();
            }
        });
    }

    void paint(juce::Graphics& g) override {
        g.fillAll(toColour(theme_.colour("color.surface.chrome")));
    }

    void resized() override {
        const int gap = juce::roundToInt(theme_.number("space.3"));
        const int header = juce::roundToInt(theme_.number("component.chrome.sectionHeaderHeight"));
        const int row = juce::roundToInt(theme_.number("component.chrome.rowHeight"));
        const int input = juce::roundToInt(theme_.number("component.chrome.inputHeight"));
        auto r = getLocalBounds().reduced(gap);
        if (licences_.isVisible()) {
            back_.setBounds(r.removeFromTop(input).removeFromLeft(row * 2));
            r.removeFromTop(gap);
            licences_.setBounds(r);
            return;
        }
        if (!hosted_) {  // the host does the routing
            endpointsHeader_.setBounds(r.removeFromTop(header));
            auto line = [&](juce::Label& l, juce::ComboBox& b) {
                auto lr = r.removeFromTop(row);
                l.setBounds(lr.removeFromLeft(row * 2));
                b.setBounds(lr.withSizeKeepingCentre(lr.getWidth(), input));
            };
            line(inLabel_, inBox_);
            line(outLabel_, outBox_);
            r.removeFromTop(gap);
        }
        performanceHeader_.setBounds(r.removeFromTop(header));
        if (haptics_.isVisible()) {
            haptics_.setBounds(r.removeFromTop(row).withSizeKeepingCentre(r.getWidth(), input));
        }
        auto tempo = r.removeFromTop(row);
        tempoLabel_.setBounds(tempo.removeFromLeft(row * 2));
        tempoDown_.setBounds(tempo.removeFromLeft(input).withSizeKeepingCentre(input, input));
        tempoValue_.setBounds(tempo.removeFromLeft(row * 2));
        tempoUp_.setBounds(tempo.removeFromLeft(input).withSizeKeepingCentre(input, input));
        r.removeFromTop(gap);
        aboutHeader_.setBounds(r.removeFromTop(header));
        about_.setBounds(r.removeFromTop(row));
        if (notShared_.getText().isNotEmpty()) {
            notShared_.setBounds(r.removeFromTop(row));
        }
        licencesButton_.setBounds(r.removeFromTop(row).withSizeKeepingCentre(r.getWidth(), input));
    }

private:
    // UX-SET-01 menu: id 1 = "All devices" (a default has no None), then the endpoints of `dir`
    // (the own virtual port as "MidiSurface (this app)"), then a default no longer listed as
    // "<name> (not connected)".
    void fill(juce::ComboBox& box, std::vector<routing::EndpointRef>& refs, routing::Direction dir,
              const std::optional<routing::EndpointRef>& selected) {
        refs.clear();
        box.clear(juce::dontSendNotification);
        box.addItem("All devices", 1);
        int pick = 1;
        for (const auto& e : facade_.endpoints()) {
            if (e.direction != dir) {
                continue;
            }
            refs.push_back(e.ref);
            const int id = static_cast<int>(refs.size()) + 1;
            box.addItem(e.ownVirtual ? juce::String("MidiSurface (this app)") : e.ref.name, id);
            if (selected && selected->identifier == e.ref.identifier) {
                pick = id;
            }
        }
        if (selected && !routing::isAllDevices(*selected) && pick == 1) {
            refs.push_back(*selected);
            pick = static_cast<int>(refs.size()) + 1;
            box.addItem(selected->name + " (not connected)", pick);
        }
        box.setSelectedId(pick, juce::dontSendNotification);
    }

    // Hosted: no Input/Output (the host routes); shown again only by the app's own Settings.
    void showEndpoints(bool licencesOn = false) {
        for (juce::Component* c : std::initializer_list<juce::Component*>{
                 &endpointsHeader_, &inLabel_, &outLabel_, &inBox_, &outBox_}) {
            c->setVisible(!hosted_ && !licencesOn);
        }
    }

    void refresh() {
        tempoValue_.setText(juce::String(facade_.repeatTempo()) + " BPM",
                            juce::dontSendNotification);
        fill(inBox_, inRefs_, routing::Direction::input, facade_.defaultInput());
        fill(outBox_, outRefs_, routing::Direction::output, facade_.defaultOutput());
    }

    static std::optional<routing::EndpointRef>
    chosen(const juce::ComboBox& box, const std::vector<routing::EndpointRef>& refs) {
        if (const auto id = box.getSelectedId(); id >= 2) {
            return refs[static_cast<std::size_t>(id - 2)];
        }
        return routing::allDevices();
    }

    void choose() {
        const auto result =
            facade_.setDefaultEndpoints(chosen(inBox_, inRefs_), chosen(outBox_, outRefs_));
        if (!result.ok()) {
            about_.setText(result.error().message, juce::dontSendNotification);
        }
        refresh();
    }

    void showLicences(bool on) {
        for (juce::Component* c : std::initializer_list<juce::Component*>{
                 &endpointsHeader_, &aboutHeader_, &inLabel_, &outLabel_, &about_, &inBox_,
                 &outBox_, &licencesButton_, &performanceHeader_, &tempoLabel_, &tempoValue_,
                 &tempoDown_, &tempoUp_}) {
            c->setVisible(!on);
        }
        haptics_.setVisible(!on && facade_.hapticsAvailable());
        showEndpoints(on);
        notShared_.setVisible(!on && notShared_.getText().isNotEmpty());
        back_.setVisible(on);
        licences_.setVisible(on);
        resized();
    }

    application::AppFacade& facade_;
    const design::ResolvedTheme& theme_;
    bool hosted_;
    juce::Label notShared_;
    juce::Label endpointsHeader_, aboutHeader_, inLabel_, outLabel_, about_, performanceHeader_,
        tempoLabel_, tempoValue_;
    juce::ToggleButton haptics_;
    juce::TextButton tempoDown_{juce::String::fromUTF8("\u2212")}, tempoUp_{"+"};
    juce::ComboBox inBox_, outBox_;
    juce::TextButton licencesButton_{"Open-source licences"}, back_{"Back"};
    juce::TextEditor licences_;
    std::vector<routing::EndpointRef> inRefs_, outRefs_;
    foundation::Connection conn_;
};

}  // namespace

void showSettings(const UiDeps& deps, juce::Component& anchor) {
    const int width = juce::roundToInt(deps.theme.number("component.chrome.dialogWidth"));
    // ponytail: token missing, the settings window height (macOS): eleven rows
    const int height = juce::roundToInt(deps.theme.number("component.chrome.rowHeight")) * 11;
    showPanel(anchor, "Settings", std::make_unique<SettingsView>(deps), {0, 0, width, height},
              deps.theme, deps.hosted);
}

}  // namespace ms::ui_juce
