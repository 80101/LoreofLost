<#
 @brief （概要）.hと.cppを同じ物理フォルダのフィルターへまとめる。
 @param Project （引数）整理するVisual Studioプロジェクト。ビルド対象の種類は変更しない。
 @details （詳細）プロジェクト登録から表示だけを再生成し、ヘッダー専用の階層を作らない。
#>
param([string]$Project=(Join-Path $PSScriptRoot '..\LoreofLost.vcxproj'))
$ErrorActionPreference='Stop'
$projectPath=[IO.Path]::GetFullPath($Project)
[xml]$projectXml=[IO.File]::ReadAllText($projectPath)
$namespace='http://schemas.microsoft.com/developer/msbuild/2003'
$manager=[Xml.XmlNamespaceManager]::new($projectXml.NameTable)
$manager.AddNamespace('m',$namespace)
$items=@($projectXml.SelectNodes('/m:Project/m:ItemGroup/*[@Include]',$manager) |
    Where-Object { $_.LocalName -in @('ClCompile','ClInclude','FxCompile','ResourceCompile','None','Image','Text','CustomBuild') })
$document=[Xml.XmlDocument]::new()
$document.AppendChild($document.CreateXmlDeclaration('1.0','utf-8',$null)) | Out-Null
$root=$document.CreateElement('Project',$namespace)
$root.SetAttribute('ToolsVersion','4.0')
$document.AppendChild($root) | Out-Null
$folders=[Collections.Generic.SortedSet[string]]::new([StringComparer]::Ordinal)
$records=@()
foreach ($item in $items) {
    $relative=$item.GetAttribute('Include').Replace('/','\')
    $code=$item.LocalName -in @('ClCompile','ClInclude') -or [IO.Path]::GetExtension($relative) -in @('.h','.hpp','.inl')
    $folder=if ($code) { 'ソース ファイル' } else { 'リソース ファイル' }
    $parent=[IO.Path]::GetDirectoryName($relative)
    if ($parent) { $folder+='\'+$parent }
    $current=$folder
    while ($current) {
        $folders.Add($current) | Out-Null
        $current=[IO.Path]::GetDirectoryName($current)
    }
    $records+=@{Tag=$item.LocalName;Path=$relative;Folder=$folder}
}
$group=$document.CreateElement('ItemGroup',$namespace)
$root.AppendChild($group) | Out-Null
foreach ($folder in $folders) {
    $node=$document.CreateElement('Filter',$namespace)
    $node.SetAttribute('Include',$folder)
    $identifier=$document.CreateElement('UniqueIdentifier',$namespace)
    # @details （詳細）同じフォルダは毎回同じ識別子にして、再実行による不要な差分を防ぐ。
    $hash=[Security.Cryptography.MD5]::Create()
    try { $bytes=$hash.ComputeHash([Text.Encoding]::UTF8.GetBytes($folder)) }
    finally { $hash.Dispose() }
    $identifier.InnerText='{'+[Guid]::new($bytes).ToString()+'}'
    $node.AppendChild($identifier) | Out-Null
    $group.AppendChild($node) | Out-Null
}
foreach ($tag in @($records.Tag | Sort-Object -Unique)) {
    $group=$document.CreateElement('ItemGroup',$namespace)
    $root.AppendChild($group) | Out-Null
    foreach ($record in @($records | Where-Object Tag -eq $tag | Sort-Object Path -Unique)) {
        $node=$document.CreateElement($tag,$namespace)
        $node.SetAttribute('Include',$record.Path)
        $filter=$document.CreateElement('Filter',$namespace)
        $filter.InnerText=$record.Folder
        $node.AppendChild($filter) | Out-Null
        $group.AppendChild($node) | Out-Null
    }
}
$options=[Xml.XmlWriterSettings]::new()
$options.Encoding=[Text.UTF8Encoding]::new($true)
$options.Indent=$true
$options.NewLineChars="`r`n"
$writer=[Xml.XmlWriter]::Create($projectPath+'.filters',$options)
try { $document.Save($writer) } finally { $writer.Dispose() }
Write-Output "Grouped $($records.Count) project items by folder; headers share the source folders."
