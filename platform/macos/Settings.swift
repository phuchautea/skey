import SwiftUI

struct Reference: View {
    private let rows = [
        ("Sắc", "as", "a1", "á"), ("Huyền", "af", "a2", "à"),
        ("Hỏi", "ar", "a3", "ả"), ("Ngã", "ax", "a4", "ã"),
        ("Nặng", "aj", "a5", "ạ"), ("Mũ", "aa   ee   oo", "a6   e6   o6", "â   ê   ô"),
        ("Móc", "ow   uw", "o7   u7", "ơ   ư"), ("Trăng", "aw", "a8", "ă"),
        ("Đ ngang", "dd", "d9", "đ"), ("Bỏ dấu", "asz", "a10", "a")
    ]

    var body: some View {
        VStack(spacing: 0) {
            line("Dấu", "Telex", "VNI", "Kết quả").fontWeight(.semibold)
                .foregroundStyle(.secondary).background(.primary.opacity(0.035))
            ForEach(rows.indices, id: \.self) { i in
                Divider()
                let row = rows[i]
                line(row.0, row.1, row.2, row.3)
            }
        }
    }

    private func line(_ name: String, _ telex: String, _ vni: String, _ result: String) -> some View {
        HStack {
            Text(name).frame(maxWidth: .infinity, alignment: .leading)
            Text(telex).monospaced().frame(maxWidth: .infinity, alignment: .leading)
            Text(vni).monospaced().frame(maxWidth: .infinity, alignment: .leading)
            Text(result).fontWeight(.medium).frame(width: 86, alignment: .leading)
        }
        .padding(.horizontal, 22).frame(height: 37)
    }
}
