"""Build native file-backed candidate catalogs without inventing record semantics."""
from pathlib import Path, PurePosixPath
import json
import re

ROOT=Path(__file__).resolve().parents[2]
inventory=json.loads((ROOT/'Data/Original/Inventories/desktop-static-20261101.json').read_text())
files=inventory['files']
by_path={f['relative_path']:f for f in files}
scenarios=[]
for file in files:
    match=re.fullmatch(r'TBD/([XYZ]_\d\d|M\d_\d\d)/MissionInfo\.tbd',file['relative_path'])
    if not match:continue
    folder=str(PurePosixPath(file['relative_path']).parent)
    family='campaign_candidate' if match[1][0] in 'XYZ' else 'multiplayer_candidate'
    scenarios.append({'native_directory':folder,'candidate_id':match[1],
                      'classification':family,'classification_evidence':'INFERRED',
                      'files':[{'relative_path':f['relative_path'],'sha256':f['sha256']} for f in files
                               if str(PurePosixPath(f['relative_path']).parent)==folder],
                      'title':None,'faction':None,'objectives':None,
                      'implementation':'NOT_IMPLEMENTED','comparison':'NOT_RUN'})
parts=[{'native_file':f['relative_path'],'sha256':f['sha256'],
        'scope':'Resource bundle, not a unique gameplay component count',
        'component_ids':None,'stats':None,'implementation':'NOT_IMPLEMENTED'}
       for f in files if re.fullmatch(r'TBD/RobotParts[^/]+\.tbd',f['relative_path'])]
report={'schema':'mf.native-catalog-candidates.v1','evidence':'VERIFIED_RESOURCE',
        'native_build_sha256':by_path['MFatigue.exe']['sha256'],
        'scope':'Installed file-backed candidates; scenario type/faction/title and gameplay records remain unresolved',
        'scenarios':scenarios,'combot_resource_bundles':parts}
(ROOT/'Data/Original/catalog.native.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
print(json.dumps({'scenarios':len(scenarios),'campaign_candidates':sum(s['classification']=='campaign_candidate' for s in scenarios),
                  'multiplayer_candidates':sum(s['classification']=='multiplayer_candidate' for s in scenarios),
                  'combot_resource_bundles':len(parts)}))
