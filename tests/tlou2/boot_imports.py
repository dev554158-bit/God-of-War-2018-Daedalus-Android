"""Check CUSA07820 01.09 startup imports even when unit tests use C helpers directly."""
from pathlib import Path
import re
import sys

expected = {
    "BOwybKVa3Do#libSceRemoteplay": "sceRemoteplayTerminate",
    "UaLjloJinow#libSceSharePlay": "sceSharePlayTerminate",
    "DUWhxkyVPj4#libSceShareUtility": "sceShareUtilityTerminate",
    "karnJhakdKg#libSceShareUtility": "sceShareUtilityAdvanceSetUploadContentData",
    "u4bCGkqhOB4#libSceShareUtility": "sceShareUtilityAdvanceInitialize",
    "isruqthpYcw#libSceSharePlay": "sceSharePlayInitialize",
    "k1SwgkMSOM8#libSceRemoteplay": "sceRemoteplayInitialize",
    "Kiwv9r4IZCc#libSceHttp": "sceHttpCreateConnection",
    "-xm7kZQNpHI#libSceHttp": "sceHttpSetEpoll",
    "59tL1AQBb8U#libSceHttp": "sceHttpUnsetEpoll",
    "1e2BNwI-XzE#libSceHttp": "sceHttpSendRequest",
    "hPTXo3bICzI#libSceHttp": "sceHttpParseResponseHeader",
    "P5pdoykPYTk#libSceHttp": "sceHttpReadData",
    "qe7oZ+v4PWA#libSceHttp": "sceHttpDeleteRequest",
    "qISjDHrxONc#libSceHttp": "sceHttpWaitRequest",
    "0a2TBNfE3BU#libSceHttp": "sceHttpGetStatusCode",
    "wYhXVfS2Et4#libSceHttp": "sceHttpDestroyEpoll",
    "Aeu5wVKkF9w#libSceHttp": "sceHttpCreateRequestWithURL",
    "yuO2H2Uvnos#libSceHttp": "sceHttpGetResponseContentLength",
    "6381dWF+xsQ#libSceHttp": "sceHttpCreateEpoll",
    "EY28T2bkN7k#libSceHttp": "sceHttpAddRequestHeader",
    "5LZA+KPISVA#libSceHttp": "sceHttpUriBuild",
    "P6A3ytpsiYc#libSceHttp": "sceHttpDeleteConnection",
    "aCYPMSUIaP8#libSceHttp": "sceHttpGetAllResponseHeaders",
    "IWalAn-guFs#libSceHttp": "sceHttpUriParse",
    "sWQiqKvYTVA#libSceHttp": "sceHttpAbortWaitRequest",
    "s2-NPIvz+iA#libSceHttp": "sceHttpSetNonblock",
    "A9cVMUtEp4Y#libSceHttp": "sceHttpInit",
    "Ik-KpLTlf7Q#libSceHttp": "sceHttpTerm",
    "DK+GoXCNT04#libSceHttp": "sceHttpsLoadCert",
    "hdpVEUDFW3s#libSceSsl": "sceSslInit",
    "0K1yQ6Lv-Yc#libSceSsl": "sceSslTerm",
    "4I8vEpuEhZ8#libSceHttp": "sceHttpDeleteTemplate",
    "0gYjPTR-6cY#libSceHttp": "sceHttpCreateTemplate",
    "htyBOoWeS58#libSceHttp": "sceHttpsSetSslCallback",
    "VjhsmxpcezI#libSceAudiodec": "sceAudiodecInitLibrary",
    "h5jSB2QIDV0#libSceAudiodec": "sceAudiodecTermLibrary",
    "Tp+ZEy69mLk#libSceAudiodec": "sceAudiodecDeleteDecoder",
    "O3f1sLMWRvs#libSceAudiodec": "sceAudiodecCreateDecoder",
    "KHXHMDLkILw#libSceAudiodec": "sceAudiodecDecode",
}

src = Path(sys.argv[1]) / "src"
names = dict(re.findall(r'\{"([^"]+)",\s*"([^"]+)"\}', (src / "import_names.inc").read_text()))
exports = set()
for unit in ("runtime_services.c", "runtime_videodec.c"):
    exports.update(re.findall(r'\{"(sce\w+)",\s*\w+\}', (src / unit).read_text()))
missing = [nid for nid, symbol in expected.items()
           if names.get(nid) != symbol or symbol not in exports]
if missing:
    sys.exit("Missing startup bindings: " + ", ".join(missing))
print(f"{len(expected)} startup bindings OK")
